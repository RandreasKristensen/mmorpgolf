#include "doctest.h"

#include "renderer/shadow_map_schedule.h"

#include "test_support.h"

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

#include <cmath>

namespace {
constexpr int resolution = 256;

shadow_style schedule_style() {
    shadow_style style;
    style.map_extent = 160.0f;
    style.map_sun_degrees = 0.25f;
    style.map_fade_seconds = 2.0f;
    style.map_recenter_meters = 12.0f;
    return style;
}

// The sun `degrees` further west along an afternoon's arc.
glm::vec3 sun_at(const float degrees) {
    const glm::vec4 turned = glm::rotate(glm::mat4(1.0f), glm::radians(degrees), glm::vec3(0.3f, 0.0f, 1.0f)) *
        glm::vec4(glm::normalize(glm::vec3(-0.5f, 0.6f, 0.3f)), 0.0f);
    return glm::normalize(glm::vec3(turned));
}

// Where `world` falls on the map, in texels across.
glm::vec2 texel_of(const shadow_map_fit& fit, const glm::vec3& world) {
    return glm::vec2(shadow_map_coords(fit, world)) * static_cast<float>(resolution);
}

float fraction(const float value) {
    return value - std::floor(value);
}

// A course far from its origin: a sun turning about the origin slides a grid there furthest.
const glm::vec3 far_eye(900.0f, 12.0f, -700.0f);
}

TEST_CASE("the shadow map's texels stay put on the ground while the sun creeps and the camera walks") {
    const shadow_style style = schedule_style();
    shadow_map_schedule schedule;
    const glm::vec3 spot = far_eye + glm::vec3(5.0f, -10.0f, 3.0f);
    const shadow_map_plan first = schedule.update(sun_at(0.0f), far_eye, 0.0f, style, resolution);
    CHECK(first.refit);
    const glm::vec2 held = texel_of(first.current, spot);
    // Each frame the sun turns a little (less than a step in all) and the camera walks, staying near where the
    // map was centred: nothing is refit, so a redraw for any other reason draws the same texels.
    for (int frame = 1; frame <= 100; ++frame) {
        const glm::vec3 eye = far_eye + glm::vec3(0.08f * static_cast<float>(frame), 0.0f, 0.05f * static_cast<float>(frame));
        const shadow_map_plan plan = schedule.update(sun_at(0.002f * static_cast<float>(frame)), eye, frame / 60.0f, style, resolution);
        CHECK(!plan.refit);
        CHECK(!plan.previous.has_value());
        const glm::vec2 now = texel_of(plan.current, spot);
        CHECK(now.x == held.x);
        CHECK(now.y == held.y);
    }
    // Walking on past the recentring distance moves the map's square, by whole texels: the ground keeps its texels.
    const shadow_map_plan moved = schedule.update(sun_at(0.2f), far_eye + glm::vec3(40.0f, 0.0f, 0.0f), 2.0f, style, resolution);
    CHECK(moved.refit);
    const glm::vec2 after = texel_of(moved.current, spot);
    CHECK(after != held);
    CHECK(near(fraction(after.x), fraction(held.x), 0.02f));
    CHECK(near(fraction(after.y), fraction(held.y), 0.02f));
}

TEST_CASE("the shadow map's sun steps once the sun has turned its step, then fades from the old sun's map") {
    const shadow_style style = schedule_style();
    shadow_map_schedule schedule;
    schedule.update(sun_at(0.0f), far_eye, 10.0f, style, resolution);
    const shadow_map_plan crept = schedule.update(sun_at(0.2f), far_eye, 11.0f, style, resolution);
    CHECK(!crept.refit);
    CHECK(crept.sun == sun_at(0.0f));
    const shadow_map_plan step = schedule.update(sun_at(0.3f), far_eye, 12.0f, style, resolution);
    CHECK(step.refit);
    REQUIRE(step.previous.has_value());
    CHECK(near(step.previous_share, 1.0f, 1e-6f));
    // The old map is the old sun's: a point lands on it as the first map put it.
    const shadow_map_fit old_sun = fit_shadow_map(sun_at(0.0f), far_eye, style.map_extent, resolution);
    const glm::vec3 spot = far_eye + glm::vec3(-20.0f, -12.0f, 8.0f);
    CHECK(near(texel_of(*step.previous, spot).x, texel_of(old_sun, spot).x, 1e-3f));
    CHECK(near(texel_of(*step.previous, spot).y, texel_of(old_sun, spot).y, 1e-3f));

    const shadow_map_plan half = schedule.update(sun_at(0.31f), far_eye, 13.0f, style, resolution);
    CHECK(!half.refit);
    REQUIRE(half.previous.has_value());
    CHECK(near(half.previous_share, 0.5f, 1e-5f));
    const shadow_map_plan faded = schedule.update(sun_at(0.32f), far_eye, 14.0f, style, resolution);
    CHECK(!faded.previous.has_value());
    CHECK(faded.previous_share == 0.0f);
}

TEST_CASE("a shadow map fade ends at once when the clock goes back") {
    const shadow_style style = schedule_style();
    shadow_map_schedule schedule;
    schedule.update(sun_at(0.0f), far_eye, 50.0f, style, resolution);
    REQUIRE(schedule.update(sun_at(1.0f), far_eye, 51.0f, style, resolution).previous.has_value());
    CHECK(!schedule.update(sun_at(1.0f), far_eye, 0.5f, style, resolution).previous.has_value());
}

TEST_CASE("a point's coordinates on the previous sun's map are found from its coordinates on this one") {
    const shadow_map_fit now = fit_shadow_map(sun_at(0.5f), far_eye, 160.0f, resolution);
    const shadow_map_fit before = fit_shadow_map(sun_at(0.0f), far_eye, 160.0f, resolution);
    const glm::mat4 between = shadow_map_between(now, before);
    for (const glm::vec3& offset : {glm::vec3(0.0f), glm::vec3(30.0f, -12.0f, -50.0f), glm::vec3(-60.0f, 4.0f, 20.0f)}) {
        const glm::vec3 spot = far_eye + offset;
        const glm::vec3 found = glm::vec3(between * glm::vec4(shadow_map_coords(now, spot), 1.0f));
        const glm::vec3 direct = shadow_map_coords(before, spot);
        CHECK(near(found.x, direct.x, 1e-5f));
        CHECK(near(found.y, direct.y, 1e-5f));
        CHECK(near(found.z, direct.z, 1e-5f));
    }
}
