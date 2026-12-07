#include "renderer/swing_pose.h"
#include "renderer/camera_local.h"
#include "renderer/figure_shape.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <utility>
#include <glm/geometric.hpp>

std::array<swing_arm_pose, 2> swing_arms_at(const glm::vec3& feet, const float yaw, const render_club_pose& club,
                                          const float eye_height, const float ball_radius) {
    const float h = eye_height * figure_height_scale;
    const glm::vec3 front = yaw_direction(yaw);
    const glm::vec3 left = yaw_left(front);
    const glm::vec3 grip = swing_club_grip(club, ball_radius);
    const glm::vec3 shaft = swing_club_shaft(club, ball_radius);
    const glm::vec3 palm_front = safe_normalize(glm::cross(shaft, left), front);
    std::array<swing_arm_pose, 2> arms;
    for (std::size_t i = 0; i < arms.size(); ++i) {
        const bool right = i == 1U;
        const bool lead = right == club.left_handed;
        const glm::vec3 side = right ? -left : left;
        swing_arm_pose& arm = arms[i];
        // Bent over the ball at address: the shoulders forward and down, so the
        // arms hang to the grip below the eyes rather than reaching from beside them.
        const glm::vec3 shoulder = bent_at_hips(figure_shoulder, club.bend_radians);
        arm.shoulder = feet + world_up * (shoulder.y * h) + side * (shoulder.x * h) + front * (shoulder.z * h);
        arm.wrist = grip - shaft * ((lead ? 0.015f : 0.070f) * h);
        const glm::vec3 reach = arm.wrist - arm.shoulder;
        const glm::vec3 out = side - world_up;
        const glm::vec3 bend = safe_normalize(out - reach * (glm::dot(out, reach) /
            std::max(glm::dot(reach, reach), 1.0e-6f)), side);
        arm.elbow = 0.5f * (arm.shoulder + arm.wrist) + bend * ((lead ? 0.05f : 0.12f) * h);
        arm.radius = figure_arm_radius * h;
        arm.hand = posed_model(arm.wrist, shaft, palm_front, glm::vec3(0.025f, 0.035f, 0.026f) * h);
    }
    return arms;
}

void append_swing_hands(prop_batch& batch, const std::array<swing_arm_pose, 2>& pose,
                        const glm::vec3& skin, const glm::vec3& shirt, const bool arms, const int skip_arm) {
    for (std::size_t i = 0; i < pose.size(); ++i) {
        if (static_cast<int>(i) == skip_arm) { continue; }
        const swing_arm_pose& arm = pose[i];
        if (arms) {
            for (const auto& [from, to] : {std::pair{arm.shoulder, arm.elbow}, std::pair{arm.elbow, arm.wrist}}) {
                batch.append(prop_mesh::cylinder, local_segment_model(glm::vec3(0.0f), glm::vec3(0, 0, 1), from, to, arm.radius), shirt, 0.0f);
            }
            batch.append(prop_mesh::sphere, local_sphere_model(glm::vec3(0.0f), glm::vec3(0, 0, 1), arm.elbow, arm.radius), shirt, 0.0f);
        }
        batch.append(prop_mesh::sphere, arm.hand, skin, 0.0f);
    }
}
