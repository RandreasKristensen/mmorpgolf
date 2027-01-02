#include "core/render_gear.h"

#include "core/render_held.h"
#include "core/render_online.h"
#include "core/render_turf.h"
#include "game/bag_handling.h"
#include "game/body_shape.h"
#include "game/cart_bridge.h"
#include "game/course_care.h"
#include "game/gear_paint.h"
#include "game/golf_bag.h"
#include "game/golf_cart.h"
#include "game/left_club_play.h"
#include "game/mode_dispatch.h"
#include "game/play_area.h"
#include "physics/vector_math.h"
#include "renderer/bag_batch.h"
#include "renderer/cart_batch.h"
#include "renderer/dap_pose.h"
#include "renderer/prop_pieces.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

namespace {
const char* mount_of(const cart_seat seat) {
    return seat == cart_seat::driver ? "driver_bag" : "passenger_bag";
}

bool is_me(const game_state& game, const std::uint64_t account) {
    return account == 0 || account == game.online.account_id;
}

// The cart (its owner, 0: mine) that `account`'s bag at `place` is strapped on.
std::uint64_t strapped_on(const game_state& game, const bag_place& place, const std::uint64_t account) {
    const std::uint64_t owner = place.cart_owner != 0 ? place.cart_owner : account;
    return is_me(game, owner) ? 0 : owner;
}

std::string item_model(const game_state& game, const std::string& id) {
    const item_definition* item = game.items.find(id);
    return item != nullptr ? item->model : std::string();
}

float eased(const float t) {
    return t * t * (3.0f - 2.0f * t);
}

// `cart` as drawn with its model: on its wheels, going over or lying on a side.
render_cart drawn_cart(const game_state& game, const cart_in_world& cart, const std::string& model_name,
                       const prop_model& model, cart_fit_memo& fits) {
    const std::uint64_t revision = game.static_anchors.revision * 1000003ULL + game.terrain_render_revision;
    if (fits.revision != revision) {
        fits.entries.clear();
        fits.revision = revision;
    }
    const auto found = std::find_if(fits.entries.begin(), fits.entries.end(),
                                    [&cart](const cart_fit_memo::entry& held) { return held.owner == cart.owner; });
    cart_fit_memo::entry& held = found != fits.entries.end() ? *found : fits.entries.emplace_back();
    const cart_pose& shown = cart.falling.value_or(cart.pose);
    if (found == fits.entries.end() || held.position != shown.position || held.yaw != shown.yaw ||
        held.condition != cart.condition || held.lying != shown.lying || held.model != model_name) {
        const auto ground = [&game](const glm::vec3& point) { return terrain_height(game.area, point); };
        const cart_footing footing = cart_footing_at(game.area, shown.position, shown.yaw, game.tuning.cart);
        const auto held_up = [&game, &footing](const glm::vec3& point) {
            return footing_height(game.area, footing, point, game.tuning.cart);
        };
        held.owner = cart.owner;
        held.position = shown.position;
        held.yaw = shown.yaw;
        held.condition = cart.condition;
        held.lying = shown.lying;
        held.model = model_name;
        held.fit = shown.lying ? cart_rolled(shown.position, *shown.lying, model, ground)
                               : cart_on_ground(shown.position, shown.yaw, model, held_up);
    }
    render_cart drawn = held.fit;
    drawn.driven = cart.driven;
    drawn.steer = cart.steer;
    drawn.paint = gear_paint_of(game, cart.owner);
    return drawn;
}

// `owner`'s cart (0: mine) as drawn, with its model.
std::optional<std::pair<render_cart, const prop_model*>> find_drawn_cart(const game_state& game, const std::uint64_t owner,
                                                                          const prop_catalog& props, cart_fit_memo& fits) {
    for (const cart_in_world& cart : carts_in_world(game)) {
        const auto model = props.find(item_model(game, cart.item));
        if (cart.owner == owner && model != props.end()) {
            return std::make_pair(drawn_cart(game, cart, model->first, model->second, fits), &model->second);
        }
    }
    return std::nullopt;
}

// The frame of `owner`'s bag (`model`) at `place`: set down, on `figure`'s
// back, or strapped on a cart.
std::optional<glm::mat4> bag_frame_at(const game_state& game, const bag_place& place, const std::uint64_t owner,
                                      const render_remote_avatar& figure, const prop_model& model, const prop_catalog& props,
                                      cart_fit_memo& fits) {
    switch (place.where) {
    case bag_where::on_ground:
        return ground_bag_frame(render_ground_bag{std::string(), place.position, place.yaw, {}, {}}, model);
    case bag_where::on_back:
        return back_bag_frame(figure, game.tuning.camera.walking_eye_height * figure.scale, model);
    case bag_where::on_cart: {
        const auto cart = find_drawn_cart(game, strapped_on(game, place, owner), props, fits);
        if (!cart || cart->second->mounts.count(mount_of(place.seat)) == 0) {
            return std::nullopt;
        }
        return mounted_frame(cart_frame(cart->first), cart->second->mount(mount_of(place.seat)), model);
    }
    }
    return std::nullopt;
}

// The middle of `club`'s head as drawn in `frame`: of its head's pieces.
glm::vec3 head_middle(const prop_model& club, const glm::mat4& frame, const float loft_degrees) {
    glm::vec3 sum(0.0f);
    float count = 0.0f;
    for (const prop_piece& piece : prop_pieces(club, frame, club_head_pose(club, loft_degrees))) {
        if (piece.part->tag == "club_head") {
            sum += glm::vec3(piece.model[3]);
            count += 1.0f;
        }
    }
    return count > 0.0f ? sum / count : glm::vec3(frame * glm::vec4(club.point("face"), 1.0f));
}

// Whether `account`'s bag is on its way somewhere, drawn as handled instead.
bool bag_moving(const game_state& game, const std::uint64_t account) {
    if (is_me(game, account)) {
        return game.handling && game.handling->kind == handling_kind::bag;
    }
    const auto avatar = game.remote_avatars.find(account);
    return avatar != game.remote_avatars.end() && avatar->second.handling &&
        avatar->second.handling->kind == handling_kind::bag;
}

}

std::string bag_model_of(const game_state& game, const std::uint64_t account) {
    if (is_me(game, account)) {
        return item_model(game, equipped_loadout(game).bag);
    }
    const std::optional<shown_bag> theirs = remote_bag(game, account);
    return theirs ? theirs->model : std::string();
}

std::optional<std::size_t> bag_club_at(const glm::mat4& view_proj, const std::vector<std::pair<std::size_t, glm::vec3>>& heads,
                                       const glm::vec2& cursor, const float aspect, const std::optional<std::size_t> held) {
    // A head's zone reaches this far round it, in shares of the picture's
    // half height; the held club keeps the cursor until another head is
    // nearer than this share of the held one's distance.
    constexpr float pick_reach = 0.3f;
    constexpr float pick_hold = 0.8f;
    std::optional<std::size_t> nearest;
    float best = pick_reach;
    std::optional<float> held_distance;
    for (const auto& [slot, head] : heads) {
        const glm::vec4 clip = view_proj * glm::vec4(head, 1.0f);
        if (clip.w <= 0.0f) {
            continue;
        }
        const glm::vec2 off = glm::vec2(clip) / clip.w - cursor;
        // Square zones: the larger of the distances across and up.
        const float distance = std::max(std::abs(off.x) * aspect, std::abs(off.y));
        if (held == slot) { held_distance = distance; }
        if (distance < best) {
            best = distance;
            nearest = slot;
        }
    }
    if (held_distance && *held_distance < pick_reach && nearest && best >= *held_distance * pick_hold) {
        return held;
    }
    return nearest;
}

std::vector<render_bag_club> bag_clubs_of(const game_state& game, const std::uint64_t account) {
    std::vector<render_bag_club> clubs;
    const bool mine = is_me(game, account);
    const auto row = mine ? game.online.bags.end() : game.online.bags.find(account);
    for (std::size_t i = 0; i < game.clubs.size(); ++i) {
        const club_definition& club = game.clubs[i];
        bool standing = mine ? club_in_my_bag(game, i) : row != game.online.bags.end();
        if (!mine && standing) {
            const std::vector<std::string>& carried = row->second.carried_clubs;
            standing = std::find(carried.begin(), carried.end(), club.id) == carried.end() &&
                std::none_of(game.online.left_clubs.begin(), game.online.left_clubs.end(), [&](const auto& left) {
                    return left.second.account_id == account && left.second.club_id == club.id;
                });
        }
        if (standing) {
            const float lift = mine ? bag_club_lift(game, i) * game.tuning.player.bag_view.lift : 0.0f;
            clubs.push_back(render_bag_club{club.model, club.spec.static_loft_degrees, i, game.clubs.size(), lift});
        }
    }
    return clubs;
}

void add_handling(render_data& data, render_remote_avatar& figure, const game_state& game, const bag_handling& handling,
                  const std::uint64_t owner, const std::string& bag_model, const prop_catalog& props, cart_fit_memo& fits) {
    const auto bag = props.find(bag_model);
    if (bag == props.end()) {
        return;
    }
    const prop_model& model = bag->second;
    const float t = handling_progress(handling, game.tuning.player);
    const float eye_height = game.tuning.camera.walking_eye_height * figure.scale;
    if (handling.kind == handling_kind::bag) {
        const std::optional<glm::mat4> from = bag_frame_at(game, handling.from, owner, figure, model, props, fits);
        const std::optional<glm::mat4> to = bag_frame_at(game, handling.to, owner, figure, model, props, fits);
        if (!from || !to) {
            return;
        }
        const render_handled_prop moving{bag_model, gear_paint_of(game, owner), *from, *to, eased(t), bag_arc_height, 0.0f, 1.0f,
                                         bag_clubs_of(game, owner)};
        data.handled_props.push_back(moving);
        figure.bag_model.clear();
        figure.reach = glm::vec3(handled_prop_frame(moving) * glm::vec4(model.point("mouth"), 1.0f));
        // Down to the ground and up again; less to a cart's side.
        const bool low = handling.from.where == bag_where::on_ground || handling.to.where == bag_where::on_ground;
        figure.crouch = (low ? 1.0f : 0.4f) * std::sin(glm::pi<float>() * t);
        return;
    }
    const std::optional<glm::mat4> at = bag_frame_at(game, handling.to, owner, figure, model, props, fits);
    if (!at) {
        return;
    }
    // A club down into the bag, then another drawn out of it; one alone
    // takes the whole handling.
    const bool both = !handling.club_out.empty() && !handling.club_in.empty();
    const bool putting_back = both ? t < 0.5f : !handling.club_out.empty();
    const club_definition* club = find_club(game.clubs, putting_back ? handling.club_out : handling.club_in);
    const auto club_prop = club != nullptr ? props.find(club->model) : props.end();
    if (club_prop == props.end()) {
        return;
    }
    const float part = !both ? t : putting_back ? t * 2.0f : (t - 0.5f) * 2.0f;
    render_remote_avatar carrying = figure;
    carrying.carried_club_model = club->model;
    carrying.carried_club_loft_degrees = club->spec.static_loft_degrees;
    lean_carried_clubs(carrying, game, props, fits);
    figure.carried_club_lean = carrying.carried_club_lean;
    figure.carried_club_hold = carrying.carried_club_hold;
    const handled_club_pose pose = handling_club_pose(figure, eye_height, *at, model, club_prop->second, part, !putting_back);
    // Its head grows to its drawn size out of the bag and back as it goes in.
    const float out_of_bag = putting_back ? 1.0f - part : part;
    const float head_scale = 1.0f + (club_head_scale(game.tuning.scale) - 1.0f) * out_of_bag;
    data.handled_props.push_back(render_handled_prop{club->model, std::nullopt, pose.frame, pose.frame, 0.0f, 0.0f,
                                                    club->spec.static_loft_degrees, head_scale, {}});
    figure.carried_club_model.clear();
    figure.reach = pose.hand;
}

void add_carts_and_bags(render_data& data, const game_state& game, const prop_catalog& props, render_remote_avatar* me,
                        cart_fit_memo& fits, const std::vector<cart_in_world>& scripted_carts) {
    std::vector<cart_in_world> carts = carts_in_world(game);
    carts.insert(carts.end(), scripted_carts.begin(), scripted_carts.end());
    fits.entries.erase(std::remove_if(fits.entries.begin(), fits.entries.end(),
                                      [&carts](const cart_fit_memo::entry& held) {
                                          return std::none_of(carts.begin(), carts.end(), [&held](const cart_in_world& cart) {
                                              return cart.owner == held.owner;
                                          });
                                      }),
                       fits.entries.end());
    for (const cart_in_world& cart : carts) {
        const auto model = props.find(item_model(game, cart.item));
        if (model == props.end()) {
            continue;
        }
        render_cart drawn = drawn_cart(game, cart, model->first, model->second, fits);
        drawn.model = model->first;
        drawn.owner = cart.owner;
        if (game.bag.where == bag_where::on_cart && strapped_on(game, game.bag, 0) == cart.owner && !bag_moving(game, 0)) {
            drawn.bags[mount_of(game.bag.seat)] = render_strapped_bag{bag_model_of(game, 0), gear_paint_of(game, 0), bag_clubs_of(game, 0)};
        }
        if (is_online(game)) {
            for (const auto& [account, bag] : game.online.bags) {
                if (!is_me(game, account) && bag.place.where == bag_where::on_cart &&
                    strapped_on(game, bag.place, account) == cart.owner && !bag_moving(game, account)) {
                    drawn.bags[mount_of(bag.place.seat)] =
                        render_strapped_bag{bag_model_of(game, account), gear_paint_of(game, account), bag_clubs_of(game, account)};
                }
            }
        }
        data.carts.push_back(drawn);
        // Its sand bottle in its holder (cart.sand_bottle_at), going with it over
        // the ground, but for one in my hands: its supply, never used up.
        if (cart.condition == cart_condition::upright && !cart.falling && !bottle_taken_from(game, cart.owner)) {
            const glm::mat4 frame = cart_frame(drawn);
            const glm::vec3 up = glm::normalize(glm::vec3(frame[1]));
            render_turf_piece bottle;
            bottle.position = glm::vec3(frame * glm::vec4(game.tuning.cart.sand_bottle_at, 1.0f));
            bottle.tilt = tilt_from_up(up);
            bottle.yaw = cart.pose.yaw;
            bottle.length = bottle.width = 0.09f / game.tuning.scale.meters_per_world_unit;
            bottle.thickness = 0.28f / game.tuning.scale.meters_per_world_unit;
            bottle.paint = ground_box_paint::sand_bottle;
            data.turf_pieces.push_back(bottle);
        }
    }
    if (game.bag.where == bag_where::on_ground && !bag_moving(game, 0)) {
        data.ground_bags.push_back(
            render_ground_bag{bag_model_of(game, 0), game.bag.position, game.bag.yaw, gear_paint_of(game, 0), bag_clubs_of(game, 0)});
    }
    // Looking into my bag: where each club's head is, which the view frames.
    const auto bag = props.find(bag_model_of(game, 0));
    if (game.bag_view && bag != props.end()) {
        render_remote_avatar standing;
        standing.position = game.player.position;
        standing.yaw = game.player.yaw;
        if (const std::optional<glm::mat4> frame = bag_frame_at(game, game.bag, 0, me != nullptr ? *me : standing, bag->second, props, fits)) {
            data.bag_mouth = glm::vec3(*frame * glm::vec4(bag->second.point("mouth"), 1.0f));
            data.bag_strap_side = -glm::normalize(glm::vec3((*frame)[2]));
            for (std::size_t slot = 0; slot < game.clubs.size(); ++slot) {
                const club_definition& definition = game.clubs[slot];
                if (my_club_left_down(game, definition.id)) { continue; }
                render_bag_club club{definition.model, definition.spec.static_loft_degrees, slot, game.clubs.size(), 0.0f};
                const bool occupied = club_in_my_bag(game, slot);
                const glm::vec3 opening = glm::vec3(*frame * glm::vec4(bag_slot(bag->second, slot), 1.0f));
                if (!game.watch.held && club.slot == game.bag_view->highlighted) {
                    if (const auto model = props.find(club.model); model != props.end()) {
                        club.lift = occupied ? bag_club_lift(game, slot) * game.tuning.player.bag_view.lift : 0.0f;
                        const glm::mat4 at = bag_club_frame(*frame, bag->second, model->second, club);
                        data.bag_highlight = std::make_pair(occupied ? head_middle(model->second, at, club.loft_degrees) : opening,
                            game.clubs[club.slot].label);
                    }
                }
                club.lift = 0.0f;
                if (const auto model = props.find(club.model); model != props.end()) {
                    const glm::mat4 at = bag_club_frame(*frame, bag->second, model->second, club);
                    data.bag_heads.emplace_back(club.slot, occupied ? head_middle(model->second, at, club.loft_degrees) : opening);
                }
            }
        }
    }
    for (const lying_club& lying : clubs_lying_here(game)) {
        if (const club_definition* club = find_club(game.clubs, lying.club.club_id)) {
            data.lying_clubs.push_back(
                render_lying_club{club->model, lying.club.position, lying.club.yaw, club->spec.static_loft_degrees});
        }
    }
    if (game.handling) {
        render_remote_avatar standing;
        standing.position = game.player.position;
        standing.yaw = game.player.yaw;
        standing.left_handed = game.hand == handedness::left;
        add_handling(data, me != nullptr ? *me : standing, game, *game.handling, 0, bag_model_of(game, 0), props, fits);
    }
}

void hold_wheels(render_data& data, const prop_catalog& props, const dap_hand_size& hand) {
    const auto hold = [&](render_remote_avatar& figure, const std::uint64_t owner) {
        if (!figure.at_wheel) { return; }
        const auto cart = std::find_if(data.carts.begin(), data.carts.end(), [owner](const render_cart& drawn) { return drawn.owner == owner; });
        const auto model = cart != data.carts.end() ? props.find(cart->model) : props.end();
        if (model == props.end()) { return; }
        // Turned round to look back, the hand still on the wheel slides to
        // its top, where it can be held from beside.
        std::array<render_wheel_hand, 2> hands;
        const seat_look_pose& look = figure.look_back;
        const std::array<float, 2> to_top{look.side == -1 ? look.lift : 0.0f, look.side == 1 ? look.lift : 0.0f};
        const std::array<cart_wheel_grip, 2> grips = cart_wheel_grips(*cart, model->second, to_top);
        for (std::size_t i = 0; i < hands.size(); ++i) {
            hands[i] = render_wheel_hand{grips[i].point, grips[i].outward, grips[i].straight_outward, grips[i].towards_driver, grips[i].hub,
                grips[i].wheel_radius, fist_round_bar(grips[i].rim_radius, hand)};
        }
        figure.wheel_hands = hands;
    };
    if (data.my_figure) { hold(*data.my_figure, 0); }
    for (render_remote_avatar& figure : data.remote_avatars) { hold(figure, figure.player_id); }
}

void reach_seat_backs(render_data& data, const prop_catalog& props) {
    const auto reach = [&](render_remote_avatar& figure) {
        if (!figure.seated) { return; }
        const auto cart = std::find_if(data.carts.begin(), data.carts.end(),
            [&figure](const render_cart& drawn) { return drawn.owner == figure.seat_cart; });
        const auto model = cart != data.carts.end() ? props.find(cart->model) : props.end();
        if (model == props.end()) { return; }
        // The model's points are the driver's and the rear seat's behind it;
        // the seats on the passenger's side mirror them.
        const bool rear = rear_seat(figure.seat);
        glm::vec3 left = model->second.point(rear ? "rear_seat_back_left_wrist" : "seat_back_left_wrist");
        glm::vec3 right = model->second.point(rear ? "rear_seat_back_right_wrist" : "seat_back_right_wrist");
        if (front_seat(figure.seat) == cart_seat::passenger) {
            const glm::vec3 driver_left = left;
            left = glm::vec3(-right.x, right.y, right.z);
            right = glm::vec3(-driver_left.x, driver_left.y, driver_left.z);
        }
        const glm::mat4 frame = cart_frame(*cart);
        figure.seat_back_wrists = std::array<glm::vec3, 2>{glm::vec3(frame * glm::vec4(left, 1.0f)), glm::vec3(frame * glm::vec4(right, 1.0f))};
    };
    if (data.my_figure) { reach(*data.my_figure); }
    for (render_remote_avatar& figure : data.remote_avatars) { reach(figure); }
}

void grip_cart_roofs(render_data& data, const prop_catalog& props) {
    const auto grip = [&](render_remote_avatar& figure) {
        if (!figure.push) { return; }
        const auto cart = std::find_if(data.carts.begin(), data.carts.end(),
            [&figure](const render_cart& drawn) { return drawn.owner == figure.push_cart; });
        const auto model = cart != data.carts.end() ? props.find(cart->model) : props.end();
        if (model == props.end()) { return; }
        const float h = data.avatar_eye_height * figure.scale * figure_height_scale;
        const glm::vec3 chest = figure.position + world_up * (figure_shoulder.y * h);
        const std::array<glm::vec3, 2> hands =
            cart_roof_grips(*cart, model->second, chest, 2.0f * figure_shoulder.x * h, figure.push_tipped);
        const glm::vec3 to = horizontal(0.5f * (hands[0] + hands[1]) - figure.position);
        if (glm::dot(to, to) > 0.0f) {
            figure.yaw = det_atan2(to.x, to.z);
        }
        figure.push_hands = hands;
    };
    if (data.my_figure) { grip(*data.my_figure); }
    for (render_remote_avatar& figure : data.remote_avatars) { grip(figure); }
}
