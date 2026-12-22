#include "renderer/plane_mirror.h"

#include <algorithm>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

glm::mat4 plane_mirror(const glm::vec4& plane) {
    const glm::vec3 n(plane);
    glm::mat4 mirror(1.0f);
    for (int column = 0; column < 3; ++column) {
        for (int row = 0; row < 3; ++row) { mirror[column][row] -= 2.0f * n[column] * n[row]; }
    }
    mirror[3] = glm::vec4(-2.0f * plane.w * n, 1.0f);
    return mirror;
}

float plane_side(const glm::vec4& plane, const glm::vec3& point) {
    return glm::dot(glm::vec3(plane), point) + plane.w;
}

mirror_view reflect_view(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& eye, const glm::vec4& plane,
                         const glm::mat4& crop) {
    mirror_view reflected;
    const glm::mat4 mirror = plane_mirror(plane);
    reflected.plane = plane;
    reflected.view = view * mirror;
    reflected.eye = glm::vec3(mirror * glm::vec4(eye, 1.0f));
    reflected.projection = projection;
    // Replace the near clipping plane with the mirror's. In clip space the
    // near plane is row2 + row3; its opposite far corner stays on z = w.
    const glm::vec4 clip_plane = glm::transpose(glm::inverse(reflected.view)) * plane;
    const auto sign = [](const float x) { return x < 0.0f ? -1.0f : 1.0f; };
    const glm::vec4 far = glm::inverse(projection) * glm::vec4(sign(clip_plane.x), sign(clip_plane.y), 1, 1);
    const float denominator = glm::dot(clip_plane, far);
    const glm::vec4 near = clip_plane * (2.0f / std::max(denominator, 1.0e-6f));
    for (int column = 0; column < 4; ++column) { reflected.projection[column][2] = near[column] - projection[column][3]; }
    reflected.projection = crop * reflected.projection;
    reflected.sky_projection = crop * projection;
    return reflected;
}
