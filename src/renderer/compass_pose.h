#pragma once

// The compass held up in the hand without the clubs, a right-hander's left: out of the pocket and
// up in front of the chest, flat in the palm so its needle swings free and
// points north, below the eye where a glance down reads it. One pose for my
// first-person view, every figure and its reflection. The compass model's
// origin is the middle of its case's bottom, its face up its z and its top
// (where the lubber mark is) along its y; its needle parts are tagged
// "needle" and turn about its z.
#include "game/address_view.h"
#include "game/game_tuning.h"
#include "game/prop_loader.h"
#include "renderer/dap_pose.h"
#include "renderer/prop_batch.h"
#include "renderer/prop_pieces.h"
#include "renderer/swing_pose.h"

#include <optional>

#include <glm/mat4x4.hpp>

struct compass_pose {
    dap_hand_pose hand;
    glm::mat4 frame{1.0f};
    bool right = false;  // in the right hand
    float raised = 0.0f;
};
struct render_remote_avatar;

// From the arm and hand at rest (`resting_arm`, `resting_hand`) up to where
// `tuning` holds it from `eye`, `raised` of the way.
compass_pose compass_pose_at(float yaw, float eye_height, const eye_view& eye, bool right, float raised,
                             float meters_per_unit, const compass_tuning& tuning, const dap_hand_size& hand_size,
                             const swing_arm_pose& resting_arm, const std::optional<dap_hand_pose>& resting_hand);
// `figure`'s compass from the arm and hand it rises from, held where they
// look but no further round than the chest reaches (as the watch).
compass_pose compass_pose_for(const render_remote_avatar& figure, const eye_view& eye, float raised, const game_tuning& tuning);

// The needle's turn about the compass's face, so its north end (the model's
// +y) points north (world -Z) whichever way the compass is held.
prop_part_pose compass_needle_pose(const glm::mat4& frame);
// The compass and the hand holding it.
void append_compass(prop_batch& batch, const compass_pose& pose, const prop_model& compass, const glow_floors& glow,
                    const glm::vec3& skin, const glm::vec3& shirt);
