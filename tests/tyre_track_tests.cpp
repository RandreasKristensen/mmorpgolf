#include "doctest.h"

#include "core/render_marks.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "game/movement_marks.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
// A cart driven on hole 1's green at 3 m/s, turning through a quarter circle
// of `radius_m` (0 for straight), sliding sideways at `slide_mps`: the ruts
// it laid, and where its rear wheels were each step.
struct drive {
    std::vector<ground_mark> ruts;
    std::vector<glm::vec3> wheels;
};

drive across_green(const game_state& state, const float radius_m, const float slide_mps, const weather_state& weather = {}) {
    const course_hole& hole = state.holes.front();
    const float unit = state.tuning.scale.meters_per_world_unit;
    const cart_spec spec = my_cart_spec(state);
    float yaw = yaw_towards(hole.tee_position, hole.pin_position);
    glm::vec3 at = hole.pin_position - yaw_direction(yaw) * (2.0f / unit);
    const float step_m = 0.05f;
    const int steps = static_cast<int>(radius_m > 0.0f ? radius_m * glm::half_pi<float>() / step_m : 4.0f / step_m);
    drive out;
    mark_trail trail;
    for (int i = 0; i <= steps + 1; ++i) {
        const glm::vec3 forward = yaw_direction(yaw);
        const glm::vec3 left = yaw_left(forward);
        const glm::vec3 moving = forward * 3.0f + left * slide_mps;
        // The last step stands still, ending the ruts under way.
        const glm::vec2 velocity = i <= steps ? glm::vec2(moving.x, moving.z) : glm::vec2(0.0f);
        const glm::vec3 ground = sample_area(state.area, at).point;
        trail_step step = tyres_step(trail, state.area, ground, yaw, velocity, spec, 0, weather, state.tuning);
        trail = step.trail;
        out.ruts.insert(out.ruts.end(), step.marks.begin(), step.marks.end());
        const glm::vec3 axle =
            ground + forward * ((0.5f * (state.tuning.cart.body_front - state.tuning.cart.body_back) - 0.5f * spec.wheelbase_m) / unit);
        out.wheels.push_back(axle + left * (0.5f * spec.track_m / unit));
        out.wheels.push_back(axle - left * (0.5f * spec.track_m / unit));
        at += forward * (step_m / unit);
        if (radius_m > 0.0f) {
            yaw = wrap_angle(yaw + step_m / radius_m);
        }
    }
    return out;
}

// The ruts drawn from my state, made just now and lasting a minute.
render_data drawn(game_state& state, std::vector<ground_mark> ruts) {
    for (ground_mark& rut : ruts) {
        rut.made_at_ms = shot_unix_ms(state);
        rut.expires_at_ms = rut.made_at_ms + 60000;
    }
    state.marks.marks = ruts;
    state.player.position = state.holes.front().pin_position;
    render_data data;
    add_ground_marks(data, state);
    return data;
}

std::vector<glm::vec3> every_triangle(const render_data& data) {
    std::vector<glm::vec3> out;
    for (const auto& layer : data.ground_marks.triangles) {
        for (const std::vector<glm::vec3>& paint : layer) {
            out.insert(out.end(), paint.begin(), paint.end());
        }
    }
    return out;
}

float cross_2d(const glm::vec3& a, const glm::vec3& b, const glm::vec3& p) {
    return (b.x - a.x) * (p.z - a.z) - (b.z - a.z) * (p.x - a.x);
}

bool covered(const std::vector<glm::vec3>& triangles, const glm::vec3& point) {
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3) {
        const float u = cross_2d(triangles[i], triangles[i + 1], point);
        const float v = cross_2d(triangles[i + 1], triangles[i + 2], point);
        const float w = cross_2d(triangles[i + 2], triangles[i], point);
        if ((u >= 0.0f && v >= 0.0f && w >= 0.0f) || (u <= 0.0f && v <= 0.0f && w <= 0.0f)) {
            return true;
        }
    }
    return false;
}

float area_2d(const std::vector<glm::vec3>& triangles) {
    float total = 0.0f;
    for (std::size_t i = 0; i + 2 < triangles.size(); i += 3) {
        total += 0.5f * std::abs(cross_2d(triangles[i], triangles[i + 1], triangles[i + 2]));
    }
    return total;
}

std::size_t count_of(const render_data& data, const std::size_t fade, const ground_paint paint) {
    return data.ground_marks.triangles[fade][static_cast<std::size_t>(paint)].size();
}
}

TEST_CASE("a cart turning on a green lays short ruts that follow the curve, each starting where the last ended") {
    const game_state state = started_hole();
    const drive turned = across_green(state, 3.0f, 0.0f);
    REQUIRE(turned.ruts.size() > 20);
    CHECK(std::all_of(turned.ruts.begin(), turned.ruts.end(), [](const ground_mark& rut) { return rut.ground == terrain_material::green; }));
    const float unit = state.tuning.scale.meters_per_world_unit;
    // A quarter turn in steps of at most rut_turn_degrees, plus one step of overshoot, on the outer wheel's radius.
    const float longest = (3.0f + my_cart_spec(state).track_m) * glm::radians(state.tuning.marks.rut_turn_degrees) + 0.1f;
    std::size_t joined = 0;
    for (const ground_mark& rut : turned.ruts) {
        CHECK(rut.length * unit <= longest);
        const glm::vec3 end = rut.centre + yaw_direction(rut.yaw) * (0.5f * rut.length);
        joined += static_cast<std::size_t>(std::any_of(turned.ruts.begin(), turned.ruts.end(), [&](const ground_mark& other) {
            const glm::vec3 start = other.centre - yaw_direction(other.yaw) * (0.5f * other.length);
            return &other != &rut && horizontal_distance(start, end) < 0.001f / unit;
        }));
    }
    // All but each wheel's last rut lead into the next.
    CHECK(joined == turned.ruts.size() - 2);
}

TEST_CASE("a turning track draws as one unbroken strip, its outer and inner edges covered and nowhere drawn twice") {
    game_state state = started_hole();
    const drive turned = across_green(state, 3.0f, 0.0f);
    REQUIRE(!turned.ruts.empty());
    const std::vector<glm::vec3> triangles = every_triangle(drawn(state, turned.ruts));
    REQUIRE(!triangles.empty());
    const float width = turned.ruts.front().width;
    // Along each wheel's path, a little in from either edge, the ground is drawn on.
    std::size_t missed = 0;
    for (std::size_t i = 4; i + 6 < turned.wheels.size(); ++i) {
        const glm::vec3 along = horizontal(turned.wheels[i + 2] - turned.wheels[i]);
        const glm::vec3 left = yaw_left(along / glm::length(along));
        for (const float side : {0.4f, -0.4f}) {
            missed += static_cast<std::size_t>(!covered(triangles, turned.wheels[i] + left * (side * width)));
        }
    }
    CHECK(missed == 0);
    // Its area is its length by its width: no overlaps inside the turn.
    float laid = 0.0f;
    for (const ground_mark& rut : turned.ruts) {
        laid += rut.length * rut.width;
    }
    CHECK(near(area_2d(triangles), laid, 0.05f * laid));
}

TEST_CASE("a tyre sliding across a green tears the turf; rolling, it presses the grass, darker in the wet") {
    game_state state = started_hole();
    const drive rolled = across_green(state, 0.0f, 0.0f);
    const drive slid = across_green(state, 0.0f, state.tuning.marks.rut_tear_slide_mps + 0.5f);
    REQUIRE(!rolled.ruts.empty());
    REQUIRE(!slid.ruts.empty());
    CHECK(std::none_of(rolled.ruts.begin(), rolled.ruts.end(), [](const ground_mark& rut) { return rut.torn; }));
    CHECK(std::all_of(slid.ruts.begin(), slid.ruts.end(), [](const ground_mark& rut) { return rut.torn; }));

    const render_data pressed = drawn(state, rolled.ruts);
    CHECK(count_of(pressed, 0, ground_paint::green_track) > 0);
    CHECK(count_of(pressed, 0, ground_paint::green_track_edge) > 0);
    CHECK(count_of(pressed, 0, ground_paint::torn_turf) == 0);
    const render_data torn = drawn(state, slid.ruts);
    CHECK(count_of(torn, 0, ground_paint::torn_turf) > 0);

    state.weather.wetness = 1.0f;
    const render_data wet = drawn(state, rolled.ruts);
    CHECK(count_of(wet, 0, ground_paint::green_track_wet) > 0);
    CHECK(count_of(wet, 0, ground_paint::green_track) == 0);
}

TEST_CASE("a tyre track fades through its life: fresh at first, at its last step near its end") {
    game_state state = started_hole();
    const drive rolled = across_green(state, 0.0f, 0.0f);
    REQUIRE(!rolled.ruts.empty());
    std::vector<ground_mark> old = rolled.ruts;
    const std::int64_t now = shot_unix_ms(state);
    for (ground_mark& rut : old) {
        rut.made_at_ms = now - 9000;
        rut.expires_at_ms = now + 1000;
    }
    state.marks.marks = old;
    state.player.position = state.holes.front().pin_position;
    render_data data;
    add_ground_marks(data, state);
    CHECK(count_of(data, ground_fade_steps - 1, ground_paint::green_track) > 0);
    CHECK(count_of(data, 0, ground_paint::green_track) == 0);
    CHECK(count_of(drawn(state, rolled.ruts), 0, ground_paint::green_track) > 0);
}
