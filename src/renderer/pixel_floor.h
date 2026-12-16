#pragma once

// Screen coverage for thin geometry. Distant balls may miss sample centres;
// their half-pixel diameter floor avoids an oversized dot after TV upscaling.
#include <algorithm>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

inline float primitive_draw_radius(float radius, float distance, float pixel_per_meter, float silhouette) {
    return std::max(radius, 0.5f * distance * pixel_per_meter / silhouette);
}
inline float ball_pixel_radius_scale() {
    return 0.5f;
}
inline float ball_draw_radius(float radius, const glm::vec3& position, const glm::vec3& eye, float pixel_per_meter) {
    return primitive_draw_radius(radius, glm::length(position - eye), pixel_per_meter, 1.0f / ball_pixel_radius_scale());
}
inline glm::vec3 ball_draw_center(const glm::vec3& position, float radius, float drawn_radius) {
    return position + glm::vec3(0.0f, drawn_radius - radius, 0.0f);
}
