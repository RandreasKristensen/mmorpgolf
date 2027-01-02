#include "game/course_map_view.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>

course_map_view zoomed_course_map(const course_map_view& view, const float factor, const std::optional<glm::vec2>& pointer,
                                  const setup_tuning& tuning) {
    const float zoom = std::clamp(view.zoom * factor, 1.0f, std::max(1.0f, tuning.map_zoom_most));
    const glm::vec2 at = glm::clamp(pointer.value_or(glm::vec2(0.0f)), glm::vec2(-1.0f), glm::vec2(1.0f));
    // The paper point under the cursor, unzoomed, stays there.
    const glm::vec2 under = view.focus + at / view.zoom;
    const glm::vec2 reach(1.0f - 1.0f / zoom);
    return course_map_view{zoom, glm::clamp(under - at / zoom, -reach, reach)};
}

course_map_view panned_course_map(const course_map_view& view, const glm::vec2 by) {
    const glm::vec2 reach(1.0f - 1.0f / view.zoom);
    return course_map_view{view.zoom, glm::clamp(view.focus - by / view.zoom, -reach, reach)};
}

float course_map_zoom_factor(const int notches, const float travel, const setup_tuning& tuning) {
    return std::pow(tuning.map_zoom_per_notch, static_cast<float>(notches)) * std::pow(tuning.map_zoom_per_travel, travel);
}
