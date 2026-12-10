#include "renderer/tee_mat_batch.h"

#include "renderer/prop_pieces.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// AI-authored code-drawn art. Fixed tufts: no camera-dependent growth or waving plastic.
float grain(std::uint32_t seed) {
    seed = (seed ^ (seed >> 16)) * 0x7feb352du;
    seed = (seed ^ (seed >> 15)) * 0x846ca68bu;
    return static_cast<float>((seed ^ (seed >> 16)) & 65535u) / 65535.0f;
}
void box(prop_batch& batch, const glm::mat4& frame, const glm::vec3& center,
         const glm::vec3& half, const glm::vec3& color) {
    for (const auto& face : box_face_models(glm::translate(frame, center), half)) {
        batch.append(prop_mesh::quad, face, color, 0.0f);
    }
}
}

void append_tee_mats(prop_batch& batch, const std::vector<tee_box>* tees, const marker_colors& colors) {
    if (!tees) { return; }
    for (const auto& tee : *tees) {
        if (tee.grass || tee.backing <= 0.0f || tee.pile <= 0.0f) { continue; }
        const glm::vec3 up(0,1,0);
        glm::mat4 frame(1.0f);
        frame[0] = glm::vec4(glm::cross(up, tee.down_hole), 0);
        frame[1] = glm::vec4(up, 0);
        frame[2] = glm::vec4(tee.down_hole, 0);
        frame[3] = glm::vec4(tee.center, 1);
        box(batch, frame, glm::vec3(0, tee.backing * 0.5f, 0),
            glm::vec3(tee.half_width, tee.backing * 0.5f, tee.half_length), colors.tee_backing);
        const float root = tee.backing + tee.pile * 0.4f;
        box(batch, frame, glm::vec3(0, (tee.backing + root) * 0.5f, 0),
            glm::vec3(tee.half_width, (root - tee.backing) * 0.5f, tee.half_length), colors.tee_mat * 0.65f);
        const int columns = std::max(1, static_cast<int>(std::ceil(tee.half_width * 2.0f / 0.045f)));
        const int rows = std::max(1, static_cast<int>(std::ceil(tee.half_length * 2.0f / 0.045f)));
        const float dx = tee.half_width * 2.0f / columns;
        const float dz = tee.half_length * 2.0f / rows;
        for (int z = 0; z < rows; ++z) {
            for (int x = 0; x < columns; ++x) {
                const auto seed = static_cast<std::uint32_t>(z * columns + x);
                const float height = tee.pile * 0.6f;
                const glm::vec3 center(-tee.half_width + (x + 0.2f + grain(seed) * 0.6f) * dx,
                    root + height * 0.5f, -tee.half_length + (z + 0.2f + grain(seed + 317u) * 0.6f) * dz);
                const glm::vec3 color = colors.tee_mat * (0.75f + grain(seed + 911u) * 0.35f);
                const auto tuft = glm::translate(frame, center);
                for (const float angle : {0.0f, 1.570796327f}) {
                    const auto turned = glm::rotate(tuft, angle + grain(seed + 47u), up);
                    batch.append(prop_mesh::quad, glm::scale(turned, glm::vec3(dx * 0.38f, height * 0.5f, 1)), color, 0.0f);
                }
            }
        }
    }
}
