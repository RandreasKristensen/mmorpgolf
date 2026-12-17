#include "renderer/shadow_map_schedule.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>

shadow_map_plan shadow_map_schedule::update(const glm::vec3& towards_sun, const glm::vec3& eye, const float seconds,
                                            const shadow_style& style, const int resolution) {
    shadow_map_plan plan;
    if (!valid_) {
        valid_ = true;
        sun_ = towards_sun;
        anchor_ = eye;
        fading_ = false;
        plan.refit = true;
    } else if (glm::length(towards_sun - sun_) > glm::radians(style.map_sun_degrees)) {
        previous_sun_ = sun_;
        sun_ = towards_sun;
        fading_ = style.map_fade_seconds > 0.0f;
        step_seconds_ = seconds;
        plan.refit = true;
    }
    const glm::vec3 apart = shadow_light_rotation(sun_) * (eye - anchor_);
    if (std::max(std::abs(apart.x), std::abs(apart.y)) > style.map_recenter_meters || std::abs(apart.z) > style.map_extent) {
        anchor_ = eye;
        plan.refit = true;
    }
    const float faded = fading_ && seconds >= step_seconds_ ? (seconds - step_seconds_) / style.map_fade_seconds : 1.0f;
    fading_ = faded < 1.0f;
    plan.sun = sun_;
    plan.current = fit_shadow_map(sun_, anchor_, style.map_extent, resolution);
    if (fading_) {
        plan.previous = fit_shadow_map(previous_sun_, anchor_, style.map_extent, resolution);
        plan.previous_share = 1.0f - faded;
    }
    return plan;
}

glm::vec3 shadow_map_coords(const shadow_map_fit& fit, const glm::vec3& point) {
    return glm::vec3(fit.view_proj * glm::vec4(point, 1.0f)) * 0.5f + 0.5f;
}

glm::mat4 shadow_map_between(const shadow_map_fit& from, const shadow_map_fit& to) {
    // Clip space (-1..1) to the map's coordinates (0..1); both views are orthographic, so w stays 1.
    glm::dmat4 to_coords(0.5);
    to_coords[3] = glm::dvec4(0.5, 0.5, 0.5, 1.0);
    return glm::mat4(to_coords * glm::dmat4(to.view_proj) * glm::dmat4(from.world_from_map));
}
