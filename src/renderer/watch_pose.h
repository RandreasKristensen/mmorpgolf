#pragma once

// One wrist, arm and watch frame for first person, figures and shadows. The
// holder supplies their body and eye frame; the view never supplies another path.
// The watch is worn as a real one: on the back of the wrist a little up the
// forearm, its face square to it and its strap round it (wristwatch.json's
// origin is under the case back, on the skin).
#include "game/address_view.h"
#include "game/watch_state.h"
#include "renderer/swing_pose.h"
#include "renderer/dap_pose.h"
#include "game/prop_loader.h"
#include "renderer/prop_batch.h"

#include <cstddef>
#include <optional>
#include <glm/mat4x4.hpp>

struct watch_pose {
    dap_hand_pose hand;
    glm::mat4 frame{1.0f};
    bool right = false;
    float raised = 0.0f;
    float wrist_radius = 0.0f;  // the forearm's, in world units, for the strap
};
struct render_remote_avatar;

watch_pose watch_pose_at(const glm::vec3& feet, float yaw, float eye_height,
    const eye_view& eye, bool left_handed, float raised, float meters_per_unit,
    const watch_tuning& tuning, const dap_hand_size& hand_size,
    const std::optional<swing_arm_pose>& resting_arm = std::nullopt,
    const std::optional<dap_hand_pose>& resting_hand = std::nullopt);
// My watch as I read it from `eye`: grown up to `magnification` times as it
// comes up and turns to the eye, drawn that many times nearer the eye along
// its line of sight rather than scaled in place, so it looks as big without
// cutting into the arm it is on. Its case and its digits
// (renderer/watch_display.h) share this frame.
glm::mat4 read_watch_frame(const watch_pose& pose, const glm::vec3& eye, float magnification);
// How many times larger the case looks. The strap keeps the physical wrist frame.
float read_watch_size(const watch_pose& pose, const glm::vec3& eye, float magnification);
// The wristwatch model's strap, from its lugs (`lug_end`, mirrored at six)
// round an arm `wrist_radius` (world units) thick under the case back at
// `frame`'s origin, the arm along the frame's x. The model carries only the case.
inline constexpr std::size_t watch_strap_links = 14;
void append_watch_strap(prop_batch& batch, const prop_model& watch, const glm::mat4& frame, float wrist_radius);
std::size_t watch_strap_vertex_count();
void append_watch_hand(prop_batch& batch, const watch_pose& pose,
    const glm::vec3& skin, const glm::vec3& shirt, bool arm);
// Worn on the arm as `figure` has it, so its compass is posed first.
watch_pose watch_pose_for(const render_remote_avatar& figure, const eye_view& eye,
    float raised, const game_tuning& tuning);
