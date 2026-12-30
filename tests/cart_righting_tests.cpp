#include "doctest.h"

#include "cart_rules.h"
#include "game/body_contact.h"
#include "game/cart_righting.h"
#include "game/cart_seats.h"
#include "game/cart_toppling.h"
#include "game/golf_cart.h"
#include "game/server_errors.h"
#include "renderer/figure_shape.h"
#include "renderer/hud_overlay.h"
#include "renderer/remote_avatar_batch.h"
#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

namespace {
constexpr int lone = 30;

bool lifts(const std::vector<righting_holder>& holders) {
    return righting_holds(holders, lone);
}

TEST_CASE("server cart recovery waits for a wheels-down fall and permits boarding afterward") {
    game_state state = started_game(fixture_hub_course());
    const cart_spec spec = my_cart_spec(state);
    tip_my_cart(state, cart_trip_roll_rate(spec, 0.5f * cart_critical_sliding_speed(spec)));
    room_cart cart;
    cart.position = state.cart.pose.position;
    cart.yaw = state.cart.pose.yaw;
    cart.lying = *state.cart.pose.lying;
    cart.condition = cart_condition::tipped;
    cart.toppling = *state.cart.toppling;
    const toppling_world world{state.area, state.tuning, spec};
    REQUIRE(cart_on_wheels(pose_of(cart), world));
    const auto duration = static_cast<std::int64_t>(std::ceil(static_cast<double>(toppling_rest(cart.toppling.start, world).seconds) * 1000.0));
    const auto due = cart.toppling.began_ms + duration;
    CHECK(settle_cart_rule(cart, due - 1, spec, state.tuning, state.area, {}).cart->condition == cart_condition::tipped);
    const cart_decision landed = settle_cart_rule(cart, due, spec, state.tuning, state.area, {});
    REQUIRE(landed.cart.has_value());
    CHECK(landed.cart->condition == cart_condition::upright);
    CHECK(landed.cart->yaw == cart.yaw);
    const glm::vec3 door = step_out_position(pose_of(*landed.cart), cart_seat::driver, state.tuning.cart);
    CHECK(take_wheel_rule(*landed.cart, 1, door, state.tuning).cart.has_value());
    CHECK(settle_cart_rule(*landed.cart, due + 1000, spec, state.tuning, state.area, {}).cart->position == landed.cart->position);
    tip_my_cart(state, my_tip_roll_rate(state));
    cart.position = state.cart.pose.position;
    cart.yaw = state.cart.pose.yaw;
    cart.lying = *state.cart.pose.lying;
    cart.toppling = *state.cart.toppling;
    REQUIRE(!cart_on_wheels(pose_of(cart), world));
    CHECK(settle_cart_rule(cart, due + 60000, spec, state.tuning, state.area, {}).cart->condition == cart_condition::tipped);
}
}

TEST_CASE("one golfer below the Strength to lift alone never stands a tipped cart up, however long they hold") {
    CHECK(!lifts({}));
    CHECK(!lifts({{1, 1}}));
    CHECK(!lifts({{1, lone - 1}}));
}

TEST_CASE("two different golfers below the Strength to lift alone stand it up together") {
    CHECK(lifts({{1, 1}, {2, 1}}));
    CHECK(lifts({{1, lone - 1}, {2, lone - 1}, {3, 5}}));
}

TEST_CASE("the same golfer listed twice is one golfer") {
    CHECK(!lifts({{1, lone - 1}, {1, lone - 1}}));
}

TEST_CASE("a golfer of the Strength to lift alone stands it up alone, and that level is data") {
    CHECK(lifts({{1, lone}}));
    CHECK(lifts({{1, 99}}));
    CHECK(lifts({{1, 1}, {2, lone}}));
    CHECK(shipped_content().tuning.cart.lone_right_strength_level == 30);
}

TEST_CASE("the server only lets a tipped cart be held up from within reach of where it lies") {
    const game_tuning& tuning = shipped_content().tuning;
    room_cart cart{glm::vec3(10.0f, 0.0f, 10.0f), 0.0f, 0, cart_condition::upright};
    CHECK(hold_cart_error(cart, cart.position, tuning) == error_cart_upright);
    cart.condition = cart_condition::tipped;
    CHECK(hold_cart_error(cart, cart.position + glm::vec3(tuning.cart.board_reach - 0.5f, 0.0f, 0.0f), tuning).empty());
    CHECK(hold_cart_error(cart, cart.position + glm::vec3(3.0f * tuning.cart.board_reach, 0.0f, 0.0f), tuning) == error_too_far);
}

TEST_CASE("a cart on its side is lifted only from its roof's side, never pulled over from underneath") {
    const game_tuning& tuning = shipped_content().tuning;
    room_cart cart{glm::vec3(10.0f, 0.0f, 10.0f), 0.0f, 0, cart_condition::tipped};
    // On its side, its roof facing -x.
    cart.lying = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    const cart_pose lying = pose_of(cart);
    const glm::vec3 roof = horizontal(glm::mat3_cast(*lying.lying) * world_up);
    REQUIRE(glm::length(roof) > 0.9f);
    const glm::vec3 middle = cart_solid(lying, tuning.cart, 0.0f).base;
    const glm::vec3 roof_side = middle + glm::normalize(roof) * 1.5f;
    const glm::vec3 underside = middle - glm::normalize(roof) * 1.5f;
    CHECK(at_roof_side(lying, roof_side, tuning.cart));
    CHECK(!at_roof_side(lying, underside, tuning.cart));
    CHECK(hold_cart_error(cart, roof_side, tuning).empty());
    CHECK(hold_cart_error(cart, underside, tuning) == error_cart_roof_side);
    // Upside down it has no roof's side.
    cart.lying = glm::angleAxis(glm::radians(180.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    CHECK(at_roof_side(pose_of(cart), underside, tuning.cart));

    // My F offers it only from the roof's side.
    game_state state = started_game(fixture_hub_course());
    tip_my_cart(state, my_tip_roll_rate(state));
    const cart_pose mine = state.cart.pose;
    REQUIRE(mine.lying);
    const glm::vec3 my_roof = glm::normalize(horizontal(glm::mat3_cast(*mine.lying) * world_up));
    const glm::vec3 my_middle = cart_solid(mine, state.tuning.cart, 0.0f).base;
    state.player.position = anchor_on_terrain(state.area, my_middle + my_roof * 1.6f);
    CHECK(nearest_tipped_cart(state));
    state.player.position = anchor_on_terrain(state.area, my_middle - my_roof * 1.6f);
    CHECK(!nearest_tipped_cart(state));
}

TEST_CASE("a righted cart stands on the ground at its resting place, upright, yaw kept, not inside a solid") {
    game_state state = started_game(fixture_hub_course());
    const game_tuning& tuning = state.tuning;
    set_solids(state.area, {});
    room_cart tipped{anchor_on_terrain(state.area, glm::vec3(4.0f, 0.0f, 3.0f)), 0.7f, 0, cart_condition::tipped};
    tipped.lying = glm::angleAxis(glm::radians(90.0f), glm::vec3(0.0f, 0.0f, 1.0f));
    const cart_pose lying = pose_of(tipped);
    const glm::vec3 centre = cart_solid(lying, tuning.cart, 0.0f).base;
    // A post where it would stand: it stands clear of it.
    set_solids(state.area, {test_post(anchor_on_terrain(state.area, centre), 0.4f, 3.0f)});
    const cart_decision decision = right_cart_rule(tipped, tuning, state.area, {});
    REQUIRE(decision.cart);
    const cart_pose standing = pose_of(*decision.cart);
    CHECK(decision.cart->condition == cart_condition::upright);
    CHECK(!standing.lying.has_value());
    CHECK(near(wrap_angle(standing.yaw - lying.yaw), 0.0f, 0.001f));
    CHECK(near(standing.position.y, terrain_height(state.area, standing.position), 0.001f));
    CHECK(!move_among(state.area.solids, solid_mover::cart, cart_body(standing, tuning.cart), standing.position, standing.position).touched);
    CHECK(right_cart_rule(*decision.cart, tuning, state.area, {}).error == error_cart_upright);
}

TEST_CASE("a figure pushing at a cart leans towards it, hands out to it, seen from any side") {
    const scene_colors colors = test_scene_colors();
    const float eye = 1.6f;
    render_remote_avatar rest;
    rest.position = glm::vec3(0.0f);
    rest.yaw = 0.0f;
    // The cart's side is off to the figure's left and ahead: it turns to it.
    const glm::vec3 point(1.0f, 0.0f, 1.0f);
    render_remote_avatar pushing = rest;
    pose_for_push(pushing, point, 0.0f, 0, true, figure_push_settle_seconds);
    CHECK(near(pushing.yaw, glm::radians(45.0f), 0.001f));
    CHECK(pushing.push.has_value());

    const auto head_of = [&](const render_remote_avatar& figure) {
        world_marker_batch batch;
        append_remote_avatar(batch, figure, eye, 0.02f, colors);
        const auto& spheres = batch.instances(prop_mesh::sphere);
        return std::max_element(spheres.begin(), spheres.end(), [](const mesh_instance& a, const mesh_instance& b) {
                   return a.origin.y < b.origin.y;
               })->origin;
    };
    const auto hands_of = [&](const render_remote_avatar& figure) {
        world_marker_batch batch;
        append_remote_avatar(batch, figure, eye, 0.02f, colors);
        std::vector<glm::vec3> hands;
        for (const mesh_instance& limb : batch.instances(prop_mesh::cylinder)) {
            hands.push_back(limb.origin + limb.axis_y);
        }
        return hands;
    };
    // Standing upright facing the same way, for the lean alone.
    render_remote_avatar upright = pushing;
    upright.push.reset();
    upright.crouch = 0.0f;
    const glm::vec3 straight_head = head_of(upright);
    const glm::vec3 leaning_head = head_of(pushing);
    const glm::vec3 towards = glm::normalize(glm::vec3(point.x, 0.0f, point.z));
    CHECK(glm::dot(leaning_head - straight_head, towards) > 0.1f);
    CHECK(leaning_head.y < straight_head.y);

    for (const glm::vec3& eye_at : {glm::vec3(6.0f, 1.8f, -2.0f), glm::vec3(-5.0f, 2.0f, 4.0f), glm::vec3(3.0f, 1.5f, 7.0f)}) {
        const glm::mat4 vp = glm::perspective(glm::radians(60.0f), 16.0f / 9.0f, 0.05f, 100.0f) *
            glm::lookAt(eye_at, glm::vec3(0.5f, 1.0f, 0.5f), world_up);
        const auto before = project_to_screen(vp, straight_head);
        const auto after = project_to_screen(vp, leaning_head);
        const auto from = project_to_screen(vp, glm::vec3(0.0f, straight_head.y, 0.0f));
        const auto to = project_to_screen(vp, glm::vec3(point.x, straight_head.y, point.z));
        REQUIRE(before); REQUIRE(after); REQUIRE(from); REQUIRE(to);
        // On screen the head moves the way the cart lies from the figure.
        CHECK(glm::dot(*after - *before, *to - *from) > 0.0f);
    }

    // Both hands end out ahead of the body, towards the cart, not hanging.
    const std::vector<glm::vec3> hanging = hands_of(upright);
    const std::vector<glm::vec3> reaching = hands_of(pushing);
    const auto forwardmost = [&towards](const std::vector<glm::vec3>& points) {
        float best = -1.0e9f;
        for (const glm::vec3& point_at : points) { best = std::max(best, glm::dot(point_at, towards)); }
        return best;
    };
    CHECK(forwardmost(reaching) > forwardmost(hanging) + 0.1f);
}
