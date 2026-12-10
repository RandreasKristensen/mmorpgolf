#pragma once

// Screen coverage for thin geometry. Balls cover a pixel even between four
// sample centres; the sphere's polygonal silhouette needs its own allowance.
#include "renderer/primitive_mesh.h"
#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec3.hpp>

inline float primitive_draw_radius(float radius, float distance, float pixel_per_meter, float silhouette) {
    return std::max(radius, 0.5f * distance * pixel_per_meter / silhouette);
}
inline float ball_pixel_radius_scale() {
    return std::sqrt(2.0f) / (std::cos(glm::pi<float>() / primitive_sphere_longitude_segments) *
                              std::cos(glm::pi<float>() / (2 * primitive_sphere_latitude_segments)));
}
inline float ball_draw_radius(float radius, const glm::vec3& position, const glm::vec3& eye, float pixel_per_meter) {
    return primitive_draw_radius(radius, glm::length(position - eye), pixel_per_meter, 1.0f / ball_pixel_radius_scale());
}
inline glm::vec3 ball_draw_center(const glm::vec3& position, float radius, float drawn_radius) {
    return position + glm::vec3(0.0f, drawn_radius - radius, 0.0f);
}
