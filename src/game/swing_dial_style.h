#pragma once

// The shot dial's presentation data (interface/swing_dial.json). Every
// style shows the same swing information; none changes the shot's rules.

#include <glm/vec3.hpp>

struct swing_dial_style {
    // Clip-space edge clearance and lower radius; the radius tapers to
    // upper_radius_share of that size at the top, with aspect correction.
    float right_margin = 0.0f;
    float bottom_margin = 0.0f;
    float radius = 0.0f;
    float upper_radius_share = 0.0f;
    glm::vec3 face{0.0f};
    float face_alpha = 0.0f;
    glm::vec3 rim{0.0f};
    glm::vec3 ticks{0.0f};
    glm::vec3 track{0.0f};
    glm::vec3 backswing{0.0f};
    glm::vec3 window{0.0f};
    glm::vec3 overswing{0.0f};
    glm::vec3 hand_setting{0.0f};
    glm::vec3 hand_on_time{0.0f};
    glm::vec3 hand_late{0.0f};
    glm::vec3 hand_early{0.0f};
};
