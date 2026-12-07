#include "doctest.h"
#include "test_support.h"

#include "renderer/menu_backdrop.h"

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

TEST_CASE("menu backdrop projects the zenith at the centre with a fixed upright camera") {
    render_data data;
    data.area_center = glm::vec3(73.0f, 4.0f, -21.0f);
    data.camera_position = glm::vec3(10.0f, 1.6f, 20.0f);
    data.camera_target = glm::vec3(5.0f, 0.0f, 10.0f);
    frame_menu_backdrop(data);
    const glm::vec3 eye = data.camera_position;
    const glm::mat4 view = menu_backdrop_view(data);
    for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
        const glm::mat4 projection = glm::perspective(glm::radians(65.0f), aspect, 0.1f, 1000.0f);
        const glm::vec4 zenith = projection * view * glm::vec4(eye + glm::vec3(0, 100, 0), 1.0f);
        REQUIRE(zenith.w > 0.0f);
        CHECK(near(zenith.x / zenith.w, 0.0f, 0.0001f));
        CHECK(near(zenith.y / zenith.w, 0.0f, 0.0001f));
        const glm::vec4 below = projection * view * glm::vec4(eye - glm::vec3(0, 100, 0), 1.0f);
        CHECK(below.w < 0.0f);
        const glm::vec4 north = projection * view * glm::vec4(eye + glm::vec3(0, 100, -20), 1.0f);
        CHECK(north.y / north.w > 0.0f);
        for (int column = 0; column < 4; ++column) {
            for (int row = 0; row < 4; ++row) { CHECK(std::isfinite(view[column][row])); }
        }
    }
    data.camera_position = glm::vec3(-100, 20, 40);
    data.camera_target = glm::vec3(20, -10, 70);
    data.clock_seconds = 42.0f;
    frame_menu_backdrop(data);
    CHECK(near(glm::length(data.camera_position - eye), 0.0f, 0.0001f));
    CHECK(near(glm::length(data.camera_target - eye - glm::vec3(0, 1, 0)), 0.0f, 0.0001f));
}

TEST_CASE("menu backdrop keeps the place sky and weather while hiding gameplay overlays") {
    render_data data;
    data.lighting.sky_zenith = glm::vec3(0.1f, 0.2f, 0.7f);
    data.lighting.weather.cover = 0.8f;
    data.weather.rain.count = 200;
    data.clock_seconds = 123.0f;
    data.camera_underwater = true;
    data.show_rangefinder = true;
    data.show_course_map = true;
    data.show_scorecard = true;
    data.show_course_results = true;
    data.book.emplace();
    frame_menu_backdrop(data);
    CHECK(near(data.lighting.sky_zenith.z, 0.7f, 0.0001f));
    CHECK(near(data.lighting.weather.cover, 0.8f, 0.0001f));
    CHECK(data.weather.rain.count == 200);
    CHECK(near(data.clock_seconds, 123.0f, 0.0001f));
    CHECK(!data.camera_underwater);
    CHECK(!data.show_hud);
    CHECK(!data.show_rangefinder);
    CHECK(!data.show_course_map);
    CHECK(!data.show_scorecard);
    CHECK(!data.show_course_results);
    CHECK(!data.book.has_value());
}
