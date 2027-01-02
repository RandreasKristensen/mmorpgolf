#include "core/render_online.h"

#include "core/titles.h"

#include "core/render_frame.h"
#include "core/render_gear.h"

#include "game/address_play.h"
#include "game/address_view.h"

#include <array>
#include "game/gear_paint.h"
#include "game/golf_cart.h"
#include "game/group_round.h"
#include "game/loadout.h"
#include "game/social_dap.h"
#include "renderer/dap_pose.h"
#include "game/mode_dispatch.h"
#include "game/remote_players.h"
#include "game/seated_body.h"
#include "game/text_ids.h"
#include "physics/vector_math.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace {
// How far above the feet a name tag floats: over the head on foot, over
// the canopy in a cart (in eye heights).
constexpr float tag_height_on_foot = 1.30f;
constexpr float tag_height_seated = 1.55f;

std::optional<render_item_use> shown_use(const game_state& game, const std::optional<item_use_shown>& use) {
    const item_definition* item = use ? game.items.find(use->item) : nullptr;
    return item != nullptr ? std::optional<render_item_use>(render_item_use{item->model, use->elapsed}) : std::nullopt;
}

// The club in another player's hand, as their bag's row has it; none before the row.
std::string shown_club_model(const game_state& game, const std::uint64_t account) {
    const auto bag = game.online.bags.find(account);
    const club_definition* club = bag != game.online.bags.end() ? find_club(game.clubs, bag->second.club_in_hand) : nullptr;
    return club != nullptr ? club->model : std::string();
}

// Another player as drawn: what they smoke and drink, their bag on their
// back when it is, and the club in their hand: carried, and while they
// address their ball held at it, with them stood to it in their hand.
render_remote_avatar shown_avatar(const game_state& game, const std::uint64_t account, const remote_avatar& avatar,
                                  const room_player& player, const prop_catalog& props) {
    render_remote_avatar shown;
    shown.position = avatar.position;
    shown.yaw = avatar.yaw;
    shown.seated = in_cart(avatar.mode);
    shown.at_wheel = avatar.mode == motion_mode::cart;
    if (shown.seated) {
        // My own cart is drawn as owner 0.
        const std::optional<ridden_seat> ridden = shown.at_wheel ? std::nullopt : cart_ridden_by(game, account);
        const std::uint64_t cart = shown.at_wheel ? account : ridden ? ridden->owner : 0;
        shown.seat_cart = cart == game.online.account_id ? 0 : cart;
        shown.seat = shown.at_wheel ? cart_seat::driver : ridden ? ridden->seat : cart_seat::passenger;
        shown.look_back = seat_look_pose_at(avatar.look, game.tuning.cart.look_back);
        shown.head_yaw = player.motion ? wrap_angle(player.motion->gaze_yaw - avatar.yaw) : 0.0f;
    }
    shown.player_id = account;
    shown.scale = golfer_scale_of(game, account);
    if (shown.seated) { shown.sitting = posture_seated(shown.scale, game.tuning); }
    shown.group_id = player.group_id;
    shown.smoking = shown_use(game, avatar.smoking);
    shown.drinking = shown_use(game, avatar.drinking);
    shown.crouch = avatar.crouch;
    shown.left_handed = player.hand == handedness::left;
    shown.carried_club_model = shown_club_model(game, account);
    const auto bag_row = game.online.bags.find(account);
    if (const club_definition* club = bag_row != game.online.bags.end() ? find_club(game.clubs, bag_row->second.club_in_hand) : nullptr) {
        shown.carried_club_loft_degrees = club->spec.static_loft_degrees;
        for (const std::string& id : bag_row->second.carried_clubs) {
            const club_definition* spare = id != club->id ? find_club(game.clubs, id) : nullptr;
            if (spare != nullptr) { shown.carried_spares.push_back(render_bag_club{spare->model, spare->spec.static_loft_degrees, 0, 1, 0.0f}); }
        }
    }
    if (const std::optional<shown_bag> bag = remote_bag(game, account); bag && bag->place.where == bag_where::on_back) {
        shown.bag_model = bag->model;
        shown.bag_paint = gear_paint_of(game, account);
        shown.bag_clubs = bag_clubs_of(game, account);
    }
    const std::optional<remote_address> address = shown.seated ? std::nullopt : remote_address_pose(game, account);
    if (const club_definition* club = address ? find_club(game.clubs, address->setup.club_id) : nullptr) {
        const float scale = golfer_scale_of(game, account);
        const address_stance stance = stance_at_address(game.area, address->setup, club->spec, scale, game.tuning);
        shown.swing = club_pose_at(game, address->setup, address->club_raise, scale, shown_club_model(game, account), props);
        shown.position = stance.position;
        shown.yaw = stance.facing;
        const address_feet feet = address_feet_for(game.area, address->setup, club->spec, scale, game.tuning);
        shown.stance_feet = std::array<glm::vec3, 2>{feet.lead_foot, feet.trail_foot};
    }
    return shown;
}
}

std::optional<shown_bag> remote_bag(const game_state& game, const std::uint64_t account) {
    const auto bag = is_online(game) ? game.online.bags.find(account) : game.online.bags.end();
    const auto equipped = game.online.loadouts.find(account);
    if (bag == game.online.bags.end() || equipped == game.online.loadouts.end()) {
        return std::nullopt;
    }
    // An empty slot is the default bag, as their own game has it.
    const item_definition* item = game.items.find(fitted_loadout(equipped->second, game.default_loadout, game.items).bag);
    return item != nullptr ? std::optional<shown_bag>(shown_bag{bag->second.place, item->model}) : std::nullopt;
}

void add_online_render_data(render_data& data, const game_state& game, const text_assets& text, const prop_catalog& props,
                             cart_fit_memo& fits) {
    // One notice, by priority: a refusal or consequence the player must read, then
    // what is only progress. Travel is shown by its own screen, never here,
    // and a room handoff (connected, between rooms) shows nothing.
    if (game.notice) {
        data.notice_label = lookup_text(text, game.notice->text_key.c_str());
        data.notice_severity = game.notice->severity;
    } else if (game.hub_flow.ball_request && game.hub_flow.ball_wait_seconds >= game.tuning.net.notice_seconds) {
        data.notice_label = lookup_text(text, text_hub_pending);
        data.notice_severity = message_severity::status;
    } else if (is_online(game) && game.online.status != net_status::connected) {
        data.notice_label = lookup_text(text, text_hud_reconnecting);
        data.notice_severity = message_severity::error;
    }
    if (!is_online(game)) {
        return;
    }
    if (const auto pair = active_dap(game, game.online.account_id); pair && game.mode == game_mode::walking && !game.shot) {
        data.dap_hand = paired_dap_pose(*pair, game.online.account_id, game.online.server_now, game.tuning, my_golfer_scale(game));
        if (data.my_figure) {
            pose_for_dap(*data.my_figure, *data.dap_hand,
                         game.online.account_id == pair->first ? pair->first_position : pair->second_position);
        }
    }
    const float eye_height = game.tuning.camera.walking_eye_height;
    for (const auto& [account, avatar] : game.remote_avatars) {
        const auto player = game.online.players.find(account);
        if (player == game.online.players.end()) {
            continue;
        }
        data.remote_avatars.push_back(shown_avatar(game, account, avatar, player->second, props));
        if (const std::optional<glm::vec3> pushed = righting_point(game, account, avatar.position)) {
            pose_for_push(data.remote_avatars.back(), *pushed, holder_lift(game, account), held_cart(game, account).value_or(0), true,
                          figure_push_settle_seconds);
        }
        if (avatar.handling && !data.remote_avatars.back().seated && !active_dap(game, account)) {
            add_handling(data, data.remote_avatars.back(), game, *avatar.handling, account, bag_model_of(game, account), props, fits);
        }
        if (const auto pair = active_dap(game, account)) {
            pose_for_dap(data.remote_avatars.back(), paired_dap_pose(*pair, account, game.online.server_now, game.tuning, golfer_scale_of(game, account)),
                         account == pair->first ? pair->first_position : pair->second_position);
        }
        const float tag_height = eye_height *
            (data.remote_avatars.back().seated ? tag_height_seated : tag_height_on_foot * data.remote_avatars.back().scale);
        const bool offered = dap_offer_to_me(game, account) && dap_available(game, account);
        data.name_tags.push_back(render_name_tag{data.remote_avatars.back().position + world_up * tag_height,
            titled_name(text, game.achievements, game.course_names, player->second.name, player->second.title),
            relationship_to(game, player->second),
            offered ? format_text(text, text_dap_offer, {{"name", player->second.name}}) : std::string()});
    }
    for (const auto& [account, bag] : game.online.bags) {
        const std::optional<shown_bag> shown = account != game.online.account_id ? remote_bag(game, account) : std::nullopt;
        const auto avatar = game.remote_avatars.find(account);
        const bool moving = avatar != game.remote_avatars.end() && avatar->second.handling &&
            avatar->second.handling->kind == handling_kind::bag;
        if (shown && shown->place.where == bag_where::on_ground && !moving) {
            data.ground_bags.push_back(
                render_ground_bag{shown->model, shown->place.position, shown->place.yaw, gear_paint_of(game, account),
                                  bag_clubs_of(game, account)});
        }
    }
    for (const shown_ball& ball : remote_balls(game)) {
        data.remote_balls.push_back(render_remote_ball{drawn_ball_center(ball.position, game.tuning.scale, game.area.cups), ball.account_id});
    }
    for (const auto& [account, shot] : game.remote_shots) {
        add_flight_line(data, shot.trail, game.tuning.flight_path, 0);
    }
}
