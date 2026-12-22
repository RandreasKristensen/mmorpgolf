#include "game/tee_box.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace {
glm::vec3 across_of(const glm::vec3& down_hole) {
    return glm::vec3(-down_hole.z, 0.0f, down_hole.x);
}
}

tee_box place_tee_box(const hole_data& hole, const glm::vec3& down_hole, const tee_box_tuning& tuning) {
    tee_box box;
    box.center = hole.tee_position;
    box.down_hole = safe_normalize(horizontal(down_hole), glm::vec3(0.0f, 0.0f, 1.0f));
    box.half_width = tuning.width * 0.5f;
    box.half_length = tuning.length * 0.5f;
    return box;
}

ground_pad tee_box_pad(const tee_box& box) {
    return ground_pad{box.center, box.down_hole, box.half_width, box.half_length};
}

bool on_tee_box(const tee_box& box, const glm::vec3& position) {
    const glm::vec3 offset = horizontal(position - box.center);
    return std::abs(glm::dot(offset, across_of(box.down_hole))) <= box.half_width &&
        std::abs(glm::dot(offset, box.down_hole)) <= box.half_length;
}

std::optional<glm::vec3> tee_where_standing(const tee_box& box, const glm::vec3& feet, const float margin) {
    if (!on_tee_box(box, feet)) {
        return std::nullopt;
    }
    const glm::vec3 offset = horizontal(feet - box.center);
    const glm::vec3 across = across_of(box.down_hole);
    const float sideways = std::clamp(glm::dot(offset, across), -std::max(box.half_width - margin, 0.0f), std::max(box.half_width - margin, 0.0f));
    const float along = std::clamp(glm::dot(offset, box.down_hole), -std::max(box.half_length - margin, 0.0f), std::max(box.half_length - margin, 0.0f));
    return box.center + across * sideways + box.down_hole * along;
}

float distance_from_tee_box(const tee_box& box, const glm::vec3& position) {
    const glm::vec3 offset = horizontal(position - box.center);
    const float across = std::max(std::abs(glm::dot(offset, across_of(box.down_hole))) - box.half_width, 0.0f);
    const float along = std::max(std::abs(glm::dot(offset, box.down_hole)) - box.half_length, 0.0f);
    return std::sqrt(across * across + along * along);
}

const tee_box* hole_tee_box(const std::vector<tee_box>& boxes, const std::size_t hole) {
    const auto found = std::find_if(boxes.begin(), boxes.end(), [hole](const tee_box& box) { return box.hole == hole; });
    return found != boxes.end() ? &*found : nullptr;
}

void size_tee_mat(tee_box& box, const tee_box_tuning& tuning) {
    box.half_width = tuning.mat_width * 0.5f;
    box.half_length = tuning.mat_length * 0.5f;
    box.backing = tuning.mat_backing;
    box.pile = tuning.mat_pile;
    box.grass = false;
}
