#pragma once

// The golfer's two arms following the actual club grip and shaft. One pose
// for the first-person arms, figures, reflections and shadows; shot strength
// changes its takeback through render_club_pose::raise, never a second timer.

#include "renderer/prop_batch.h"
#include "renderer/swing_club.h"
#include <array>
#include <cstddef>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

struct swing_arm_pose {
    glm::vec3 shoulder{0.0f};
    glm::vec3 elbow{0.0f};
    glm::vec3 wrist{0.0f};
    glm::mat4 hand{1.0f};
    float radius = 0.0f;
};

// Left arm, right arm, in world space. `feet` and `yaw` are the stance's.
std::array<swing_arm_pose, 2> swing_arms_at(const glm::vec3& feet, float yaw, const render_club_pose& club,
                                          float eye_height, float ball_radius);

// Figures draw their own arm limbs; first person includes those same limbs.
void append_swing_hands(prop_batch& batch, const std::array<swing_arm_pose, 2>& pose,
                        const glm::vec3& skin, const glm::vec3& shirt, bool arms, int skip_arm = -1);
