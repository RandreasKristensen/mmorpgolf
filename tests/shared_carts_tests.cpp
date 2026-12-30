#include "doctest.h"

#include "core/render_frame.h"
#include "core/startup_flow.h"
#include "game/bag_handling.h"
#include "game/gear_paint.h"
#include "game/golf_bag.h"
#include "game/golf_cart.h"
#include "game/interactables.h"
#include "game/ride_sync.h"
#include "game/text_ids.h"
#include "physics/cart_fall.h"
#include "renderer/cart_batch.h"
#include "renderer/hud_overlay.h"

#include "test_support.h"

#include <algorithm>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

namespace {
constexpr std::uint64_t me = 1;
constexpr std::uint64_t other = 2;

// Online on the fixture hub course with my rows, and another player's cart
// parked `offset` from me.
game_state online_with_other_cart(const glm::vec3& offset) {
    game_state state = started_game(fixture_hub_course());
    state.play = play_mode::online;
    state.online.status = net_status::connected;
    state.online.account_id = me;
    state.online.server_now = 1000000000;
    room_player self;
    self.name = "ME";
    self.round_strokes = std::vector<int>(state.course_holes.size(), 0);
    self.motion = current_motion(state);
    self.motion_at = state.online.server_now;
    state.online.players[me] = self;
    state.online.carts[me] = room_cart{state.cart.pose.position, state.cart.pose.yaw, 0};
    state.online.carts[other] = room_cart{state.player.position + offset, 0.0f, 0};
    return state;
}

const net_command* find_command(const game_state& state, const net_command_type type) {
    for (const net_command& command : state.net_commands) {
        if (command.type == type) {
            return &command;
        }
    }
    return nullptr;
}

render_data frame_for(const game_state& state) {
    return make_render_data(state, shipped_text_assets(), shipped_content().skills, render_meshes{}, test_props(), 60.0f, false);
}

game_input pressing(bool game_input::*key) {
    game_input input;
    input.*key = true;
    return input;
}
}

TEST_CASE("a cart going over is drawn lying on the ground, never through it nor in the air, on flat ground and on a slope") {
    const prop_model& model = test_props().at("golf_cart");
    const cart_spec& spec = *shipped_content().items.find("golf_cart")->cart;
    const game_tuning& tuning = shipped_content().tuning;
    const auto lowest_over = [&](const render_cart& cart, const auto& ground) {
        prop_batch batch;
        append_cart_model(batch, cart, model, test_scene_colors());
        float lowest = 1000.0f;
        for (const prop_vertex& vertex : batch.opaque_vertices()) {
            lowest = std::min(lowest, vertex.position.y - ground(vertex.position));
        }
        return lowest;
    };
    const auto flat = [](const glm::vec3&) { return 2.0f; };
    const auto slope = [](const glm::vec3& point) { return 2.0f + 0.3f * point.z; };
    for (const float roll : {cart_tip_roll_rate(spec), -cart_tip_roll_rate(spec)}) {
        for (const int ground : {0, 1}) {
            const ground_height_at under = [&](const float x, const float z) {
                return ground == 0 ? flat(glm::vec3(x, 0.0f, z)) : slope(glm::vec3(x, 0.0f, z));
            };
            const cart_rest rest = cart_fall_rest(
                cart_fall_start{glm::vec3(0.0f, under(0.0f, 0.0f), 0.0f), 0.3f, glm::vec2(0.0f), 0.0f, roll},
                cart_fall_shape_of(spec, tuning.cart.body_front, tuning.cart.body_back), tuning.cart.fall, under);
            const render_cart cart = cart_rolled(rest.frame.origin, rest.frame.orientation, model,
                                                 [&](const glm::vec3& at) { return under(at.x, at.z); });
            const float lowest = ground == 0 ? lowest_over(cart, flat) : lowest_over(cart, slope);
            // Its lowest point just on the ground: a hair over it at most.
            CHECK(lowest > -0.06f);
            CHECK(lowest < 0.02f);
            // Lying, its roof points to the side it went over to (+x is its left).
            const glm::vec3 left = yaw_left(yaw_direction(0.3f));
            CHECK(glm::dot(cart.up, left) * roll > 0.0f);
        }
    }
}

TEST_CASE("my cart going over is seen falling from upright and ends in the pose it lies in") {
    game_state state = started_game(fixture_hub_course());
    update_game(state, game_input{}, 0.02f);
    const cart_pose standing = state.cart.pose;
    tip_my_cart(state, my_tip_roll_rate(state), glm::vec2(1.0f, 0.0f));
    const cart_pose lying = state.cart.pose;
    update_game(state, game_input{}, 0.02f);
    const cart_in_world early = carts_in_world(state).front();
    // The truth is where it lies; what is drawn is on its way there, still near upright.
    CHECK(near(early.pose.position, lying.position));
    REQUIRE(early.falling.has_value());
    CHECK(early.falling->lying.has_value());
    CHECK(glm::dot(glm::mat3_cast(*early.falling->lying)[1], world_up) > 0.8f);
    CHECK(horizontal_distance(early.falling->position, standing.position) < 1.0f);
    for (int i = 0; i < 300; ++i) {
        update_game(state, game_input{}, 0.02f);
    }
    const cart_in_world after = carts_in_world(state).front();
    CHECK(!after.falling.has_value());
    CHECK(near(after.pose.position, lying.position));
    CHECK(state.cart_falls.at(0).falling.has_value() == false);
}

TEST_CASE("offline a cart settling back on its wheels finishes its fall then can be driven again") {
    game_state state = started_game(fixture_hub_course());
    const cart_spec spec = my_cart_spec(state);
    tip_my_cart(state, cart_trip_roll_rate(spec, 0.5f * cart_critical_sliding_speed(spec)));
    const toppling_world world{state.area, state.tuning, spec};
    REQUIRE(cart_on_wheels(state.cart.pose, world));
    const cart_pose landed = state.cart.pose;
    update_game(state, game_input{}, 0.02f);
    CHECK(cart_tipped(state.cart.motion.condition));
    REQUIRE(carts_in_world(state).front().falling.has_value());
    for (int i = 0; i < 500 && cart_tipped(state.cart.motion.condition); ++i) {
        update_game(state, game_input{}, 0.02f);
    }
    REQUIRE(state.cart.motion.condition == cart_condition::upright);
    CHECK(!state.cart.pose.lying.has_value());
    CHECK(!state.cart.toppling.has_value());
    CHECK(horizontal_distance(state.cart.pose.position, landed.position) < 0.1f);
    update_game(state, game_input{}, 0.02f);
    CHECK(!state.cart_falls.at(0).turning.has_value());
    stand_at_door(state, state.cart.pose, cart_seat::driver);
    REQUIRE(seat_door_at(state).has_value());
    sit_in_cart(state);
    REQUIRE(driving_cart(state));
    const glm::vec3 from = state.cart.pose.position;
    game_input pedal;
    pedal.forward_held = true;
    for (int i = 0; i < 60; ++i) { update_game(state, pedal, 0.02f); }
    CHECK(horizontal_distance(from, state.cart.pose.position) > 0.2f);
}

TEST_CASE("another's cart seen going over plays the same fall from its row and ends lying where the row has it") {
    game_state state = online_with_other_cart(glm::vec3(20.0f, 0.0f, 0.0f));
    const cart_spec& spec = cart_spec_of(state, state.default_loadout.cart);
    room_cart& row = state.online.carts[other];
    row.position = anchor_on_terrain(state.area, row.position);
    const cart_fall_start start{row.position, 0.4f, glm::vec2(1.0f, 1.0f), 0.0f, cart_tip_roll_rate(spec)};
    const cart_pose lying = lying_pose(start, toppling_world{state.area, state.tuning, spec, nullptr});
    row.condition = cart_condition::tipped;
    row.position = lying.position;
    row.yaw = lying.yaw;
    row.lying = *lying.lying;
    row.toppling = cart_toppling{start, shot_unix_ms(state)};
    const auto theirs = [&state]() {
        for (const cart_in_world& cart : carts_in_world(state)) {
            if (cart.owner == other) {
                return cart;
            }
        }
        return cart_in_world{};
    };
    update_game(state, game_input{}, 0.02f);
    REQUIRE(theirs().falling.has_value());
    CHECK(near(theirs().pose.position, lying.position));
    for (int i = 0; i < 300; ++i) {
        update_game(state, game_input{}, 0.02f);
    }
    CHECK(!theirs().falling.has_value());
    CHECK(near(theirs().pose.position, lying.position));
    // Seen first long after, it is just lying.
    row.toppling.began_ms -= 60000;
    state.cart_falls.clear();
    update_game(state, game_input{}, 0.02f);
    CHECK(!theirs().falling.has_value());
}

TEST_CASE("bags and carts wear their owner's favourite colour, else one picked by account") {
    CHECK(gear_paint_index(gear_paint{3, 7}, 8) == 2U);
    CHECK(gear_paint_index(gear_paint{0, 7}, 8) == 7U);
    CHECK(gear_paint_index(gear_paint{0, 9}, 8) == 1U);
    CHECK(gear_paint_index(gear_paint{40, 9}, 8) == 7U);
    const figure_colors& figures = test_scene_colors().figures;
    REQUIRE(figures.bag_paints.size() == figures.cart_paints.size());
    // The bag a darker shade than its cart.
    for (std::size_t i = 0; i < figures.bag_paints.size(); ++i) {
        CHECK(luminance(figures.bag_paints[i]) < luminance(figures.cart_paints[i]));
    }

    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    state.favourite_colour = 4;
    state.online.players[other].favourite_colour = 2;
    const gear_paint mine = gear_paint_of(state, 0);
    CHECK(mine.favourite == 4U);
    CHECK(gear_paint_of(state, other).favourite == 2U);
    const render_data data = frame_for(state);
    REQUIRE(data.carts.size() == 2U);
    std::vector<std::uint8_t> favourites;
    for (const render_cart& cart : data.carts) {
        favourites.push_back(cart.paint.favourite);
    }
    CHECK(std::count(favourites.begin(), favourites.end(), std::uint8_t{4}) == 1);
    CHECK(std::count(favourites.begin(), favourites.end(), std::uint8_t{2}) == 1);
}

TEST_CASE("carrying my bag I have no cart; B straps it behind another's free seat, and their cart takes it along") {
    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    state.takes_cart = false;
    state.online.carts.erase(me);
    strap_bag_on_cart(state);
    CHECK(!own_cart(state));
    REQUIRE(bag_on_back(state));

    const cart_pose theirs = *shown_cart(state, other);
    state.player.position = anchor_on_terrain(state.area, bag_spot(theirs, cart_seat::passenger, state.tuning.cart));
    state.net_commands.clear();
    update_game(state, pressing(&game_input::move_bag), 0.016f);
    REQUIRE(state.bag.where == bag_where::on_cart);
    CHECK(state.bag.cart_owner == other);
    CHECK(state.bag.seat == cart_seat::passenger);
    const net_command* placed = find_command(state, net_command_type::place_bag);
    REQUIRE(placed != nullptr);
    CHECK(placed->bag.cart_owner == other);
    // It is being strapped on while I keep walking.
    REQUIRE(state.handling.has_value());
    const glm::vec3 standing = state.player.position;
    update_game(state, pressing(&game_input::forward_held), 0.1f);
    CHECK(horizontal_distance(state.player.position, standing) > 0.001f);
    finish_handling(state);

    // Their cart drives off with my bag on it.
    state.online.carts[other].position += glm::vec3(0.0f, 0.0f, 20.0f);
    CHECK(horizontal_distance(bag_position(state), bag_spot(*shown_cart(state, other), cart_seat::passenger, state.tuning.cart)) <
          0.001f);
}

TEST_CASE("B at a spot where another's bag is strapped says there is no room") {
    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    state.bag = bag_place{};
    // Their own bag behind their driver's seat.
    state.online.bags[other] = room_bag{bag_place{bag_where::on_cart, cart_seat::driver, 0, glm::vec3(0.0f), 0.0f}, "driver", {"driver"}, std::nullopt, 0};
    state.player.position =
        anchor_on_terrain(state.area, bag_spot(*shown_cart(state, other), cart_seat::driver, state.tuning.cart));
    update_game(state, pressing(&game_input::move_bag), 0.016f);
    CHECK(bag_on_back(state));
    CHECK(!state.notice);
    REQUIRE(state.world_words.size() == 1U);
    CHECK(state.world_words.front().text_key == text_hud_taken);
}

TEST_CASE("my cart crashed onto its side, B at its bag takes it off onto my back and I walk on; F there stands the cart up") {
    game_state state = started_game(fixture_hub_course());
    tip_my_cart(state, my_tip_roll_rate(state));
    update_game(state, game_input{}, 0.02f);
    REQUIRE(state.bag.where == bag_where::on_cart);
    CHECK(!bag_in_reach(state).has_value());
    // The bag strapped where the cart now lies, in reach.
    state.player.position = anchor_on_terrain(state.area, bag_spot(state.cart.pose, cart_seat::driver, state.tuning.cart));
    CHECK(bag_on_fallen_cart_in_reach(state).has_value());
    // Off its roof, the side it is lifted from, the bag still in reach.
    state.player.position = off_cart_roof(state.area, state.cart.pose, state.tuning.cart, 0.2f);
    CHECK(bag_on_fallen_cart_in_reach(state).has_value());
    const std::optional<interactable> near_me = nearest_interactable(state);
    REQUIRE(near_me.has_value());
    CHECK(near_me->kind == interactable_kind::tipped_cart);
    update_game(state, pressing(&game_input::move_bag), 0.02f);
    CHECK(bag_on_back(state));
    finish_handling(state);
    // Away from the cart, B sets it down to play on.
    state.player.position += glm::vec3(20.0f, 0.0f, 0.0f);
    update_game(state, pressing(&game_input::move_bag), 0.02f);
    CHECK(state.bag.where == bag_where::on_ground);
}

TEST_CASE("offline a sunk cart is towed back without my bag: it is left where the cart went in") {
    game_state state = started_game(fixture_hub_course());
    const glm::vec3 sank_at = state.cart.pose.position + glm::vec3(0.0f, 0.0f, 40.0f);
    state.cart.pose.position = anchor_on_terrain(state.area, sank_at);
    state.cart.motion.condition = cart_condition::sunk;
    REQUIRE(state.bag.where == bag_where::on_cart);
    for (int i = 0; i < static_cast<int>(my_cart_spec(state).tow_seconds / 0.05f) + 10; ++i) {
        update_game(state, game_input{}, 0.05f);
    }
    REQUIRE(state.cart.motion.condition == cart_condition::upright);
    CHECK(state.bag.where == bag_where::on_ground);
    CHECK(horizontal_distance(state.bag.position, sank_at) < 2.0f);
}

TEST_CASE("swapping clubs at my bag takes a moment: the club goes in and another comes out, and others see it too") {
    game_state state = started_hole();
    state.player.position = bag_position(state) - yaw_direction(state.cart.pose.yaw) * 0.5f;
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.bag_view.has_value());
    game_input shorter;
    shorter.bag_steps = -1;
    update_game(state, shorter, 0.016f);
    const std::string before = state.clubs[state.selected_club].id;
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.handling.has_value());
    CHECK(state.handling->kind == handling_kind::club);
    CHECK(state.handling->club_out == before);
    CHECK(state.handling->club_in == state.clubs[state.selected_club].id);
    // Halfway it is drawn on its way, and F does nothing until it is done.
    update_game(state, game_input{}, 0.5f * state.tuning.player.club_swap_seconds);
    const render_data data = frame_for(state);
    CHECK(!data.handled_props.empty());
    update_game(state, interact_input(), 0.016f);
    CHECK(state.bag_view.has_value());
    finish_handling(state);
    CHECK(state.bag_view.has_value());

    // Another's bag row starting a handling is shown from its start.
    game_state online = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    room_player them;
    them.name = "THEM";
    net_motion motion;
    motion.position = online.player.position + glm::vec3(5.0f, 0.0f, 0.0f);
    them.motion = motion;
    them.motion_at = online.online.server_now;
    online.online.players[other] = them;
    room_bag row;
    row.club_in_hand = "driver";
    row.carried_clubs = {"driver"};
    online.online.bags[other] = row;
    update_game(online, game_input{}, 0.02f);
    REQUIRE(online.remote_avatars.count(other) == 1U);
    CHECK(!online.remote_avatars.at(other).handling.has_value());
    bag_handling moved;
    moved.kind = handling_kind::bag;
    moved.from = row.place;
    row.place = bag_place{bag_where::on_ground, cart_seat::driver, 0, motion.position, 0.0f};
    moved.to = row.place;
    row.handling = moved;
    row.handled_at = online.online.server_now;
    online.online.bags[other] = row;
    update_game(online, game_input{}, 0.02f);
    REQUIRE(online.remote_avatars.at(other).handling.has_value());
    CHECK(online.remote_avatars.at(other).handling->kind == handling_kind::bag);
    for (int i = 0; i < 60; ++i) {
        update_game(online, game_input{}, 0.05f);
    }
    bag_handling swapped;
    swapped.kind = handling_kind::club;
    swapped.from = row.place;
    swapped.to = row.place;
    swapped.club_out = "driver";
    swapped.club_in = "putter";
    row.club_in_hand = "putter";
    row.carried_clubs = {"putter"};
    row.handling = swapped;
    online.online.server_now += 3000000;
    row.handled_at = online.online.server_now;
    online.online.bags[other] = row;
    update_game(online, game_input{}, 0.02f);
    REQUIRE(online.remote_avatars.at(other).handling.has_value());
    CHECK(online.remote_avatars.at(other).handling->kind == handling_kind::club);
    CHECK(online.remote_avatars.at(other).handling->club_out == "driver");
    CHECK(online.remote_avatars.at(other).handling->club_in == "putter");
}

TEST_CASE("riding together: the driver sends their cart to the rider alone, far more often, and the rider rides on it") {
    // Driving my cart with someone in my passenger seat.
    game_state driver = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    sit_in_cart(driver);
    driver.online.carts[me] = room_cart{driver.cart.pose.position, driver.cart.pose.yaw, other, cart_condition::upright, me};
    driver.net_commands.clear();
    game_input forward;
    forward.forward_held = true;
    for (int i = 0; i < 50; ++i) {
        update_game(driver, forward, 0.02f);
    }
    const auto count = [&](const net_command_type type) {
        return std::count_if(driver.net_commands.begin(), driver.net_commands.end(),
                             [type](const net_command& command) { return command.type == type; });
    };
    const float interval = driver.tuning.net.ride_motion_interval_seconds;
    CHECK(count(net_command_type::ride_motion) >= static_cast<long>(0.9f / interval));
    CHECK(count(net_command_type::ride_motion) > 3 * count(net_command_type::motion));
    // Nobody aboard: none.
    driver.online.carts[me].passenger = 0;
    driver.net_commands.clear();
    for (int i = 0; i < 20; ++i) {
        update_game(driver, forward, 0.02f);
    }
    CHECK(count(net_command_type::ride_motion) == 0);

    // Riding in another's cart: it is where its latest ride motion carries it.
    game_state rider = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    stand_at_door(rider, *shown_cart(rider, other), cart_seat::passenger);
    walk_in(rider);
    REQUIRE(rider.ride.has_value());
    rider.online.carts[other].passenger = me;
    for (int i = 0; i < 50; ++i) {
        update_game(rider, game_input{}, 0.02f);
    }
    REQUIRE(rider.ride.has_value());
    const cart_tuning& tuning = rider.tuning.cart;
    net_motion at_wheel;
    at_wheel.mode = motion_mode::cart;
    at_wheel.position = seat_position(*shown_cart(rider, other), cart_seat::driver, tuning) + glm::vec3(0.0f, 0.0f, 4.0f);
    at_wheel.yaw = 0.0f;
    at_wheel.speed = 5.0f;
    rider.online.carts[other].driver = other;
    rider.online.ride = room_ride{other, at_wheel, rider.online.server_now};
    update_game(rider, game_input{}, 0.02f);
    REQUIRE(rider.ride_shown.has_value());
    for (int i = 0; i < 20; ++i) {
        update_game(rider, game_input{}, 0.02f);
    }
    const cart_pose shown = *shown_cart(rider, other);
    CHECK(horizontal_distance(seat_position(shown, cart_seat::driver, tuning), at_wheel.position) < 0.05f);
    CHECK(near(horizontal(rider.player.position), horizontal(seat_position(shown, cart_seat::passenger, tuning)), 0.001f));
    // Carried on along it as time goes by.
    rider.online.server_now += 200000;
    update_game(rider, game_input{}, 0.02f);
    CHECK(horizontal_distance(seat_position(*shown_cart(rider, other), cart_seat::driver, tuning), at_wheel.position) > 0.5f);
}

TEST_CASE("offline carrying starts without a cart") {
    game_state state = started_game(fixture_hub_course());
    state.takes_cart = false;
    REQUIRE(test_start_course(state, fixture_hub_course()));
    CHECK(!own_cart(state)); CHECK(bag_on_back(state)); CHECK(carts_in_world(state).empty());
}

TEST_CASE("at a seat's door the prompt says walking in sits me down") {
    const text_assets& text = shipped_text_assets();
    const auto walk_in = [&](const char* action) {
        return format_text(text, text_prompt_walk_in, {{"action", lookup_text(text, action)}});
    };
    // With the prompt setting on.
    const auto prompts = [&](const game_state& state) {
        return make_render_data(state, text, shipped_content().skills, render_meshes{}, test_props(), 60.0f, true).prompts;
    };
    game_state state = started_game(fixture_hub_course());
    for (const std::string& line : prompts(state)) {
        CHECK(line != walk_in(text_prompt_drive));
    }
    stand_at_door(state, state.cart.pose, cart_seat::passenger);
    REQUIRE(!prompts(state).empty());
    CHECK(prompts(state).back() == walk_in(text_prompt_drive));

    game_state online = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    stand_at_door(online, *shown_cart(online, other), cart_seat::driver);
    REQUIRE(!prompts(online).empty());
    CHECK(prompts(online).back() == walk_in(text_prompt_ride));
}

TEST_CASE("a parked cart keeps its remembered ground fit, a moved one is fitted again") {
    game_state state = online_with_other_cart(glm::vec3(6.0f, 0.0f, 0.0f));
    const auto at_other = [&state](cart_fit_memo* fits) -> render_cart {
        const render_data data = make_render_data(state, shipped_text_assets(), shipped_content().skills, render_meshes{},
                                                  test_props(), 60.0f, false, fits);
        const glm::vec3 parked = state.online.carts.at(other).position;
        const auto found = std::find_if(data.carts.begin(), data.carts.end(), [&parked](const render_cart& cart) {
            return std::abs(cart.position.x - parked.x) < 0.001f && std::abs(cart.position.z - parked.z) < 0.001f;
        });
        CHECK(found != data.carts.end());
        return found != data.carts.end() ? *found : render_cart{};
    };
    cart_fit_memo fits;
    const render_cart fresh = at_other(nullptr);
    const render_cart first = at_other(&fits);
    CHECK(near(first.position, fresh.position, 0.0f));
    CHECK(near(first.up, fresh.up, 0.0f));
    REQUIRE(fits.entries.size() == 2U);

    // A kept fit is returned as it was, not asked for again.
    for (cart_fit_memo::entry& held : fits.entries) {
        held.fit.position.y += 5.0f;
    }
    CHECK(near(at_other(&fits).position.y, fresh.position.y + 5.0f, 0.0001f));

    state.online.carts.at(other).position.x += 1.5f;
    const render_cart moved = at_other(&fits);
    CHECK(near(moved.position, at_other(nullptr).position, 0.0f));
    CHECK(moved.position.y < fresh.position.y + 2.0f);

    state.online.carts.at(other).yaw += 0.5f;
    CHECK(near(at_other(&fits).up, at_other(nullptr).up, 0.0f));
    CHECK(fits.entries.size() == 2U);
}

TEST_CASE("scripted crowd carts are drawn and remembered like another player's") {
    game_state state = started_game(fixture_hub_course());
    cart_in_world scripted;
    scripted.owner = 77;
    scripted.pose.position = glm::vec3(8.0f, 0.0f, 3.0f);
    scripted.item = state.default_loadout.cart;
    scripted.driven = true;
    std::vector<cart_in_world> crowd{scripted};
    cart_fit_memo fits;
    const auto frame = [&]() {
        return make_render_data(state, shipped_text_assets(), shipped_content().skills, render_meshes{}, test_props(), 60.0f,
                                false, &fits, crowd);
    };
    const render_data first = frame();
    REQUIRE(first.carts.size() == carts_in_world(state).size() + 1);
    CHECK(first.carts.back().driven);
    CHECK(near(first.carts.back().position.x, 8.0f, 2.0f));
    REQUIRE(fits.entries.size() == first.carts.size());

    // Parked: its kept fit comes back. Moved: fitted afresh where it now is.
    for (cart_fit_memo::entry& held : fits.entries) { held.fit.position.y += 5.0f; }
    CHECK(near(frame().carts.back().position.y, first.carts.back().position.y + 5.0f, 0.0001f));
    crowd[0].pose.position.x += 1.0f;
    CHECK(near(frame().carts.back().position.y, first.carts.back().position.y, 1.0f));

    // A cart no longer scripted drops out of the memo.
    crowd.clear();
    CHECK(frame().carts.size() == carts_in_world(state).size());
    CHECK(fits.entries.size() == carts_in_world(state).size());
}

TEST_CASE("a cart's rear seats sit behind its front seats facing back, over the bag spots behind them") {
    const game_tuning tuning = shipped_content().tuning;
    const cart_tuning& seats = tuning.cart;
    const cart_pose cart{glm::vec3(4.0f, 1.0f, -2.0f), 0.6f};
    const glm::vec3 forward = yaw_direction(cart.yaw);
    const glm::vec3 left = yaw_left(forward);
    for (const cart_seat rear : {cart_seat::behind_driver, cart_seat::behind_passenger}) {
        const cart_seat front = front_seat(rear);
        CHECK(rear_seat(rear));
        CHECK(!rear_seat(front));
        CHECK(seat_behind(front) == rear);
        const glm::vec3 offset = seat_position(cart, rear, seats) - seat_position(cart, front, seats);
        CHECK(near(glm::dot(offset, forward), -seats.rear_seat_behind, 0.0001f));
        CHECK(near(glm::dot(offset, left), 0.0f, 0.0001f));
        // Facing the cart's back; the cart found again around someone sat there.
        CHECK(near(glm::dot(yaw_direction(seat_yaw(cart, rear)), forward), -1.0f, 0.0001f));
        const cart_pose around = cart_around_seat(seat_position(cart, rear, seats), cart.yaw, rear, seats);
        CHECK(near(around.position, cart.position, 0.0001f));
        // Its bag spot is the one behind its front seat.
        CHECK(near(bag_spot(cart, rear, seats), bag_spot(cart, front, seats)));
        // Its door is beside it, not beside the front seat.
        const glm::vec3 out = step_out_position(cart, rear, seats);
        CHECK(at_seat_door(cart, rear, out, seats));
        CHECK(!at_seat_door(cart, front, out, seats));
    }
    CHECK(glm::dot(seat_position(cart, cart_seat::behind_driver, seats) - cart.position, left) > 0.0f);
    CHECK(glm::dot(seat_position(cart, cart_seat::behind_passenger, seats) - cart.position, left) < 0.0f);
}

TEST_CASE("another's rear door seats me facing back while its bag spot is empty; a bag or a rider there takes it") {
    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    state.bag = bag_place{};
    const cart_pose theirs = *shown_cart(state, other);
    stand_at_door(state, theirs, cart_seat::behind_passenger);
    const std::optional<seat_door> door = seat_door_at(state);
    REQUIRE(door.has_value());
    CHECK(door->owner == other);
    CHECK(door->seat == cart_seat::behind_passenger);
    CHECK(!seat_door_taken(state, *door));
    // A bag strapped behind their passenger's seat, theirs or mine, sits there.
    state.online.bags[other] = room_bag{bag_place{bag_where::on_cart, cart_seat::passenger, 0, glm::vec3(0.0f), 0.0f}, "driver", {"driver"}, std::nullopt, 0};
    CHECK(seat_door_taken(state, *door));
    state.online.bags.erase(other);
    state.bag = bag_place{bag_where::on_cart, cart_seat::passenger, other, glm::vec3(0.0f), 0.0f};
    CHECK(seat_door_taken(state, *door));
    state.bag = bag_place{};
    // So does someone already sat in it; the other rear seat stays free.
    state.online.carts[other].behind_passenger = 3;
    CHECK(seat_door_taken(state, *door));
    CHECK(!seat_door_taken(state, seat_door{other, cart_seat::behind_driver, cart_seat::behind_driver}));
    state.online.carts[other].behind_passenger = 0;

    state.net_commands.clear();
    walk_in(state);
    REQUIRE(state.ride.has_value());
    CHECK(state.ride->owner == other);
    CHECK(state.ride->seat == cart_seat::behind_passenger);
    const net_command* boarded = find_command(state, net_command_type::board_cart);
    REQUIRE(boarded != nullptr);
    CHECK(boarded->cart_owner == other);
    CHECK(boarded->seat == cart_seat::behind_passenger);
    state.online.carts[other].behind_passenger = me;
    for (int i = 0; i < 100 && state.ride && state.ride->step; ++i) {
        update_game(state, game_input{}, 0.02f);
    }
    REQUIRE(state.ride.has_value());
    CHECK(state.ride->confirmed);
    CHECK(near(horizontal(state.player.position), horizontal(seat_position(theirs, cart_seat::behind_passenger, state.tuning.cart)), 0.001f));
    CHECK(near(glm::dot(yaw_direction(state.player.yaw), yaw_direction(theirs.yaw)), -1.0f, 0.001f));

    // My own cart's rear is no door: my place in it is at its wheel.
    game_state mine = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    stand_at_door(mine, mine.cart.pose, cart_seat::behind_driver);
    CHECK(!seat_door_at(mine).has_value());
}

TEST_CASE("B at a bag spot whose rear seat someone sits in says there is no room") {
    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    state.bag = bag_place{};
    state.online.carts[other].behind_driver = 3;
    state.player.position =
        anchor_on_terrain(state.area, bag_spot(*shown_cart(state, other), cart_seat::driver, state.tuning.cart));
    update_game(state, pressing(&game_input::move_bag), 0.016f);
    CHECK(bag_on_back(state));
    REQUIRE(state.world_words.size() == 1U);
    CHECK(state.world_words.front().text_key == text_hud_taken);
    // Behind the other seat there is room.
    state.world_words.clear();
    state.player.position =
        anchor_on_terrain(state.area, bag_spot(*shown_cart(state, other), cart_seat::passenger, state.tuning.cart));
    update_game(state, pressing(&game_input::move_bag), 0.016f);
    CHECK(state.bag.where == bag_where::on_cart);
    CHECK(state.bag.seat == cart_seat::passenger);
}

TEST_CASE("another player in a cart's rear seat is drawn there, facing back, on its side") {
    constexpr std::uint64_t rider = 3;
    game_state state = online_with_other_cart(glm::vec3(30.0f, 0.0f, 0.0f));
    room_cart& row = state.online.carts[other];
    row.position = anchor_on_terrain(state.area, row.position);
    row.behind_passenger = rider;
    const cart_pose theirs = pose_of(row);
    room_player them;
    them.name = "RIDER";
    net_motion motion;
    motion.mode = motion_mode::ride;
    motion.position = seat_position(theirs, cart_seat::behind_passenger, state.tuning.cart);
    them.motion = motion;
    them.motion_at = state.online.server_now;
    state.online.players[rider] = them;
    update_game(state, game_input{}, 0.02f);
    const render_data data = frame_for(state);
    const auto drawn = std::find_if(data.remote_avatars.begin(), data.remote_avatars.end(),
                                    [](const render_remote_avatar& figure) { return figure.player_id == rider; });
    REQUIRE(drawn != data.remote_avatars.end());
    CHECK(drawn->seated);
    CHECK(drawn->seat == cart_seat::behind_passenger);
    CHECK(near(horizontal(drawn->position), horizontal(seat_position(theirs, cart_seat::behind_passenger, state.tuning.cart)), 0.001f));
    // From 4 m behind the cart, looking along it: on the screen's right (the
    // cart's right), facing me.
    const glm::vec3 forward = yaw_direction(theirs.yaw);
    const glm::vec3 eye = theirs.position - forward * 4.0f + world_up * 1.5f;
    const glm::mat4 view_proj = glm::perspective(glm::radians(60.0f), 4.0f / 3.0f, 0.03f, 100.0f) *
        glm::lookAt(eye, theirs.position + world_up * 0.8f, world_up);
    const glm::vec3 head = drawn->position + world_up * 1.2f;
    const auto seen = project_to_screen(view_proj, head);
    REQUIRE(seen.has_value());
    CHECK(seen->x > 0.05f);
    const glm::vec3 nose = head + yaw_direction(drawn->yaw) * 0.3f;
    CHECK(glm::length(nose - eye) < glm::length(head - eye) - 0.2f);
}
