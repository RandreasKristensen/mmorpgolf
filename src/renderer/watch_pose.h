#pragma once

// One wrist, arm and watch frame for first person, figures and shadows. The
// holder supplies their body and eye frame; the view never supplies another path.
#include "game/address_view.h"
#include "game/watch_state.h"
#include "renderer/swing_pose.h"
#include "renderer/dap_pose.h"

#include <optional>
#include <glm/mat4x4.hpp>

struct watch_pose {
    dap_hand_pose hand;
    glm::mat4 frame{1.0f};
    bool right = false;
    float raised = 0.0f;
};
struct render_remote_avatar;

watch_pose watch_pose_at(const glm::vec3& feet, float yaw, float eye_height,
    const eye_view& eye, bool left_handed, float raised, float meters_per_unit,
    const watch_tuning& tuning, const dap_hand_size& hand_size,
    const std::optional<swing_arm_pose>& resting_arm = std::nullopt);
// My watch as I read it from `eye`: grown `magnification` times as it comes
// up, drawn that many times nearer the eye along its line of sight rather
// than scaled in place, so it looks as big without cutting into the arm it is
// on. Its case and its digits (renderer/watch_display.h) share this frame.
glm::mat4 read_watch_frame(const watch_pose& pose, const glm::vec3& eye, float magnification);
void append_watch_hand(prop_batch& batch, const watch_pose& pose,
    const glm::vec3& skin, const glm::vec3& shirt, bool arm);
watch_pose watch_pose_for(const render_remote_avatar& figure, const eye_view& eye,
    float raised, const game_tuning& tuning);
