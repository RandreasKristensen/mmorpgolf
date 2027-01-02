#include "doctest.h"

#include "game/cart_push.h"
#include "game/golf_bag.h"
#include "game/care_rules.h"
#include "game/golf_cart.h"
#include "game/shot_marks.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace {
// The first point on hole 1's line from tee to pin whose ground is `material`.
std::optional<glm::vec3> first_on_hole(const game_state& state, const terrain_material material) {
    const course_hole& hole = state.holes.front();
    for (int i = 1; i < 400; ++i) {
        const glm::vec3 point = hole.tee_position + (hole.pin_position - hole.tee_position) * (static_cast<float>(i) / 400.0f);
        const terrain_sample ground = sample_area(state.area, point);
        if (ground.material == material && ground.top_solid < 0) {
            return ground.point;
        }
    }
    return std::nullopt;
}

// My cart standing upright in a bunker of the fixture course, and me strong enough to push it alone.
std::optional<game_state> cart_in_sand() {
    game_state state = started_hole();
    const auto bunker = std::find_if(state.area.zones.begin(), state.area.zones.end(),
                                     [](const material_zone& zone) { return zone.type == material_zone_type::bunker; });
    if (bunker == state.area.zones.end() || !own_cart(state)) {
        return std::nullopt;
    }
    state.cart.pose = cart_pose{sample_area(state.area, bunker->center).point, 0.0f};
    state.cart.motion = cart_motion{};
    set_skill_level(state, "strength", state.tuning.cart.lone_right_strength_level);
    return state;
}

void stand(game_state& state, const glm::vec3& at, const float yaw) {
    state.player.position = glm::vec3(at.x, terrain_height(state.area, at), at.z);
    state.player.yaw = yaw;
}

// F held, W not, until I am braced.
void hold_to_brace(game_state& state) {
    for (float t = 0.0f; t <= state.tuning.cart.push_hold_seconds; t += 1.0f / 60.0f) {
        CHECK(!braced_seconds(state));
        update_cart_push(state, true, false, false, 1.0f / 60.0f);
    }
    update_cart_push(state, true, false, false, 1.0f / 60.0f);
    CHECK(braced_seconds(state));
}
}

TEST_CASE("a cart in sand is pushed only from its front or back end, facing it, never from a side") {
    std::optional<game_state> pushed = cart_in_sand();
    REQUIRE(pushed);
    game_state& state = *pushed;
    const cart_tuning& tuning = state.tuning.cart;
    const glm::vec3 forward = yaw_direction(state.cart.pose.yaw);
    const glm::vec3 left = yaw_left(forward);
    const glm::vec3 seat = state.cart.pose.position;

    stand(state, seat - forward * (tuning.body_back + 0.3f), state.cart.pose.yaw);
    const std::optional<cart_push_end> behind = cart_push_end_here(state);
    REQUIRE(behind);
    CHECK(behind->way == 1.0f);

    stand(state, seat + forward * (tuning.body_front + 0.3f), wrap_angle(state.cart.pose.yaw + glm::pi<float>()));
    const std::optional<cart_push_end> in_front = cart_push_end_here(state);
    REQUIRE(in_front);
    CHECK(in_front->way == -1.0f);

    stand(state, seat + left * (tuning.body_half_width + 0.3f), wrap_angle(state.cart.pose.yaw - glm::half_pi<float>()));
    CHECK(!cart_push_end_here(state));

    // Behind it but facing away: nothing.
    stand(state, seat - forward * (tuning.body_back + 0.3f), wrap_angle(state.cart.pose.yaw + glm::pi<float>()));
    CHECK(!cart_push_end_here(state));
}

TEST_CASE("braced with F a cart moves only while W pushes, away from the end I push from") {
    std::optional<game_state> pushed = cart_in_sand();
    REQUIRE(pushed);
    game_state& state = *pushed;
    const glm::vec3 forward = yaw_direction(state.cart.pose.yaw);
    const glm::vec3 start = state.cart.pose.position;
    stand(state, start - forward * (state.tuning.cart.body_back + 0.3f), state.cart.pose.yaw);
    start_cart_push(state);
    REQUIRE(state.pushing_cart);

    for (int i = 0; i < 30; ++i) {
        update_cart_push(state, true, false, false, 1.0f / 60.0f);
    }
    CHECK(horizontal_distance(state.cart.pose.position, start) < 0.001f);

    for (int i = 0; i < 30; ++i) {
        update_cart_push(state, true, false, true, 1.0f / 60.0f);
    }
    CHECK(glm::dot(state.cart.pose.position - start, forward) > 0.02f);

    update_cart_push(state, false, true, true, 1.0f / 60.0f);
    CHECK(!state.pushing_cart);
}

TEST_CASE("a cart out of sand is pushed too, so one half out of a bunker can be pushed the rest of the way") {
    game_state state = started_hole();
    REQUIRE(own_cart(state));
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    state.cart.pose = cart_pose{*fairway, 0.0f};
    state.cart.motion = cart_motion{};
    set_skill_level(state, "strength", state.tuning.cart.lone_right_strength_level);
    const glm::vec3 forward = yaw_direction(state.cart.pose.yaw);
    const glm::vec3 start = state.cart.pose.position;
    stand(state, start - forward * (state.tuning.cart.body_back + 0.3f), state.cart.pose.yaw);
    REQUIRE(cart_push_end_here(state));
    start_cart_push(state);
    REQUIRE(state.pushing_cart);
    hold_to_brace(state);
    for (int i = 0; i < 30; ++i) {
        update_cart_push(state, true, false, true, 1.0f / 60.0f);
    }
    CHECK(glm::dot(state.cart.pose.position - start, forward) > 0.02f);
}

TEST_CASE("at my cart's back with my bag on it, a tap of F opens the bag and a hold does not") {
    std::optional<game_state> pushed = cart_in_sand();
    REQUIRE(pushed);
    game_state& state = *pushed;
    strap_bag_on_cart(state);
    const glm::vec3 forward = yaw_direction(state.cart.pose.yaw);
    stand(state, state.cart.pose.position - forward * (state.tuning.cart.body_back + 0.3f), state.cart.pose.yaw);
    REQUIRE(bag_in_reach(state));

    start_cart_push(state);
    REQUIRE(state.pushing_cart);
    update_cart_push(state, false, true, false, 1.0f / 60.0f);
    CHECK(!state.pushing_cart);
    CHECK(state.bag_view.has_value());

    state.bag_view.reset();
    start_cart_push(state);
    hold_to_brace(state);
    update_cart_push(state, false, true, false, 1.0f / 60.0f);
    CHECK(!state.pushing_cart);
    CHECK(!state.bag_view.has_value());
}

TEST_CASE("the sand bottle stands in the cart model's holder, against the nose of its body, away from the bags") {
    const game_tuning& tuning = shipped_content().tuning;
    const prop_model& cart = test_props().at("golf_cart");
    const auto holder = std::find_if(cart.parts.begin(), cart.parts.end(),
                                     [](const prop_part& part) { return part.tag == "sand_bottle_holder"; });
    REQUIRE(holder != cart.parts.end());
    const glm::vec3 foot = tuning.cart.sand_bottle_at;
    CHECK(near(holder->at.x, foot.x, 0.001f));
    CHECK(near(holder->at.z, foot.z, 0.001f));
    CHECK(holder->at.y > foot.y);
    // Within the body's width and just ahead of its nose, not floating off a corner.
    CHECK(std::abs(foot.x) + 0.045f < 0.6f);
    CHECK(foot.z > 1.32f);
    CHECK(foot.z < 1.45f);
    const glm::vec3 spot = sand_bottle_spot(glm::vec3(10.0f, 0.0f, 5.0f), 0.0f, tuning.cart);
    CHECK(near(spot, glm::vec3(10.0f, 0.0f, 5.0f) + foot, 0.001f));
}

TEST_CASE("a full iron from a green takes a divot, repaired by hand with no penalty") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> green = first_on_hole(state, terrain_material::green);
    REQUIRE(green);
    const std::vector<club_definition>& clubs = shipped_content().clubs;
    const club_definition& iron = *std::find_if(clubs.begin(), clubs.end(), [](const club_definition& club) { return club.label == "8I"; });
    shot_setup setup = stock_swing(iron, state.tuning, 1.0f);
    setup.ball_start = *green;
    setup.aim_angle = yaw_towards(*green, state.holes.front().pin_position);
    const shot_record record{setup, 5, {}, {}};
    shot_course course = make_shot_course(state.area, 0, weather_state{}, state.place, {}, state.tuning);
    const shot_marks made = marks_from_shot(record, shot_result{}, iron, course, state.tuning);
    const auto divot = std::find_if(made.marks.begin(), made.marks.end(), [](const ground_mark& mark) {
        return mark.kind == mark_kind::divot_hole && mark.ground == terrain_material::green;
    });
    REQUIRE(divot != made.marks.end());

    place_marks marks;
    marks.marks.push_back(*divot);
    care_context golfer;
    golfer.position = divot->centre;
    const std::optional<care_action> repair = care_action_at(marks, golfer, state.tuning);
    REQUIRE(repair);
    CHECK(repair->kind == care_action_kind::repair_mark);
    CHECK(!improves_lie({*divot}, divot->centre, state.holes.front().pin_position, state.tuning.marks, 1.0f));
}
