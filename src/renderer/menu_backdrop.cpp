#include "renderer/menu_backdrop.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace {
// How far the lens is shifted up, in half pictures: past 1 the horizon lies under the picture.
constexpr float lens_shift = 1.1f;
// In the menu's big pixels all the drops would run together into flat grey in
// the sky's own colour: this share of them, paler than the sky behind.
constexpr float menu_rain_share = 0.12f;
constexpr float menu_rain_brightness = 2.0f;
constexpr float menu_rain_alpha = 0.6f;
}

void frame_menu_backdrop(render_data& data) {
    data.camera_position = data.area_center;
    // North, away from the sun's glare.
    data.camera_target = data.camera_position + glm::vec3(0.0f, 0.0f, -1.0f);
    data.camera_underwater = false;
    data.camera_water_level = 0.0f;
    data.show_hud = false;
    data.show_rangefinder = false;
    data.show_course_map = false;
    data.show_scorecard = false;
    data.show_course_results = false;
    data.book.reset();
    data.god_menu.reset();
    data.vignettes.clear();
}

glm::mat4 menu_backdrop_projection(const glm::mat4& projection) {
    return glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -lens_shift, 0.0f)) * projection;
}

render_streaks menu_rain(render_streaks rain) {
    rain.velocity.z = 0.0f;
    rain.offset.z = 0.0f;
    rain.count = static_cast<int>(std::ceil(menu_rain_share * static_cast<float>(rain.count)));
    rain.color *= menu_rain_brightness;
    rain.alpha = std::max(rain.alpha, menu_rain_alpha);
    return rain;
}
