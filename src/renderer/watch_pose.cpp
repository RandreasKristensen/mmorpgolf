#include "renderer/watch_pose.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

watch_pose watch_pose_at(const glm::vec3& feet, const float yaw, const float eye_height,
    const eye_view& eye, const bool left_handed, const float raised, const float meters_per_unit,
    const watch_tuning& tuning, const dap_hand_size& hand_size,
    const std::optional<swing_arm_pose>& resting_arm) {
    const float h = eye_height * figure_height_scale;
    const float unit = 1.0f / meters_per_unit;
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 left = yaw_left(forward);
    const float side = left_handed ? -1.0f : 1.0f;
    swing_arm_pose rest;
    rest.shoulder = feet + left * (side * figure_shoulder.x * h) + world_up * (figure_shoulder.y * h);
    rest.wrist = feet + left * (side * figure_hanging_hand.x * h) + world_up * (figure_hanging_hand.y * h);
    rest.elbow = 0.5f * (rest.shoulder + rest.wrist);
    rest.radius = figure_arm_radius * h;
    if (resting_arm) { rest = *resting_arm; }
    const float amount = std::clamp(raised, 0.0f, 1.0f);
    const float eased = amount * amount * (3.0f - 2.0f * amount);
    const glm::mat4 view = camera_view_frame(eye.position, eye.position + eye.direction);
    const glm::vec3 lifted =
        glm::vec3(view * glm::vec4(glm::vec3(side * tuning.side_meters, -tuning.below_eye_meters, tuning.ahead_meters) * unit, 1.0f));
    watch_pose pose;
    pose.right = left_handed;
    pose.raised = amount;
    const glm::vec3 wrist = glm::mix(rest.wrist, lifted, eased);
    const glm::vec3 elbow = glm::mix(rest.elbow, 0.5f * (rest.shoulder + lifted) +
        (left * side - world_up) * (tuning.elbow_out_meters * unit), eased);
    const glm::vec3 normal = safe_normalize(glm::mix(-forward, eye.position - lifted, eased), -forward);
    // Raised, the face's top is the view's top: world up squared to a face
    // looking up at a downward gaze would spin it as the head tilts.
    const glm::vec3 top = safe_normalize(glm::mix(world_up, glm::vec3(view[1]), eased), world_up);
    const glm::vec3 up = safe_normalize(top - normal * glm::dot(top, normal), left);
    pose.frame = posed_model(wrist + normal * rest.radius, up, normal, glm::vec3(unit));
    const glm::vec3 fingers = safe_normalize(glm::mix(-world_up, -left * side, eased), -world_up);
    const glm::vec3 facing = -normal;
    // A fist, its back and the watch to the eye. The hand blocks are a right
    // hand's (dap_pose.h): a left hand's thumb is on the other side.
    dap_hand_size fist = hand_size;
    fist.curl_radians = glm::radians(tuning.fist_curl_degrees);
    pose.hand = dap_hand_pose{rest.shoulder, elbow, wrist,
        wrist + fingers * (0.5f * hand_size.palm.y), fingers, facing,
        glm::cross(fingers, facing) * (left_handed ? 1.0f : -1.0f), 1.0f, yaw, rest.radius, fist};
    return pose;
}

glm::mat4 read_watch_frame(const watch_pose& pose, const glm::vec3& eye, const float magnification) {
    const float size = glm::mix(1.0f, magnification, pose.raised);
    glm::mat4 frame = pose.frame;
    frame[3] += glm::vec4((eye - glm::vec3(frame[3])) * (1.0f - 1.0f / size), 0.0f);
    return frame;
}

void append_watch_hand(prop_batch& batch, const watch_pose& pose,
    const glm::vec3& skin, const glm::vec3& shirt, const bool arm) {
    append_dap_hand(batch, pose.hand, skin, shirt, arm);
}

watch_pose watch_pose_for(const render_remote_avatar& figure, const eye_view& eye,
    const float raised, const game_tuning& tuning) {
    const float height = tuning.camera.walking_eye_height * figure.scale;
    const float h = height * figure_height_scale;
    const bool right = figure.left_handed;
    const float side = right ? -1.0f : 1.0f;
    const glm::vec3 feet = figure.position - world_up * (figure.seated ? 0.0f : figure_crouch_drop * figure.crouch * h);
    std::optional<swing_arm_pose> rest;
    if (figure.swing) {
        rest = swing_arms_at(figure.position, figure.yaw, *figure.swing, height,
            tuning.scale.ball_visual_radius_meters)[right ? 1U : 0U];
    } else if (figure.seated) {
        const glm::vec3 hand = figure.at_wheel ? figure_wheel_hand : figure_lap_hand;
        const glm::vec3 left = yaw_left(yaw_direction(figure.yaw));
        const glm::vec3 front = yaw_direction(figure.yaw);
        swing_arm_pose arm;
        arm.shoulder = feet + left * (side * figure_shoulder.x * h) + world_up * (figure_shoulder.y * h);
        arm.wrist = feet + (left * (side * hand.x) + world_up * hand.y + front * hand.z) * h;
        arm.elbow = (arm.shoulder + arm.wrist) * 0.5f;
        arm.radius = figure_arm_radius * h;
        rest = arm;
    }
    return watch_pose_at(feet, figure.yaw, height, eye, figure.left_handed, raised,
        tuning.scale.meters_per_world_unit, tuning.player.watch, golfer_hand_size(tuning), rest);
}
