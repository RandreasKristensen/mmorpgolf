#include "doctest.h"
#include "test_support.h"

#include "renderer/menu_backdrop.h"

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

TEST_CASE("behind a menu only sky shows and rain falls down the picture, never at the eye") {
    for (const float fov : {50.0f, 65.0f, 90.0f}) {
        render_data data;
        data.camera_fov_degrees = fov;
        data.area_center = glm::vec3(73.0f, 4.0f, -21.0f);
        data.camera_position = glm::vec3(10.0f, 1.6f, 20.0f);
        data.camera_target = glm::vec3(5.0f, 0.0f, 10.0f);
        frame_menu_backdrop(data);
        const glm::vec3 eye = data.camera_position;
        const glm::mat4 view = glm::lookAt(eye, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
        for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
            const glm::mat4 view_proj = menu_backdrop_projection(glm::perspective(glm::radians(fov), aspect, 0.1f, 1000.0f)) * view;
            const auto on_screen = [&](const glm::vec3& point) {
                const glm::vec4 clip = view_proj * glm::vec4(point, 1.0f);
                CHECK(clip.w > 0.0f);
                return glm::vec2(clip) / clip.w;
            };
            // The horizon is under the picture.
            CHECK(on_screen(eye + glm::vec3(0.0f, 0.0f, -500.0f)).y < -1.0f);
            // Drops come straight down it, at its edges too.
            for (const float across : {-4.0f, 0.0f, 4.0f}) {
                const glm::vec3 drop = eye + (data.camera_target - eye) * 6.0f + glm::vec3(across, 3.0f, 0.0f);
                const glm::vec2 fall = on_screen(drop - glm::vec3(0.0f, 0.3f, 0.0f)) - on_screen(drop);
                CHECK(fall.y < -0.01f);
                CHECK(std::abs(fall.x) < 0.001f);
            }
        }
        // Fixed, wherever I was.
        data.camera_position = glm::vec3(-100, 20, 40);
        frame_menu_backdrop(data);
        CHECK(near(data.camera_position, eye, 0.0001f));
    }
}

TEST_CASE("behind a menu the rain is fewer, paler drops, and dry weather has none") {
    render_streaks rain;
    rain.count = 1000;
    rain.alpha = 0.2f;
    rain.color = glm::vec3(0.5f);
    rain.velocity = glm::vec3(2.0f, -8.0f, 3.0f);
    const render_streaks shown = menu_rain(rain);
    CHECK(shown.count > 0);
    CHECK(shown.count < rain.count / 2);
    CHECK(shown.color.g > rain.color.g);
    CHECK(shown.alpha > rain.alpha);
    CHECK(near(shown.velocity, glm::vec3(2.0f, -8.0f, 0.0f), 0.0001f));
    rain.count = 0;
    CHECK(menu_rain(rain).count == 0);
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
