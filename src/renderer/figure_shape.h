#pragma once

// The figure's drawn proportions (remote_avatar_batch.h draws it), shared
// with the dap's hand so my arm in first person is the figure's arm; its
// body and address posture are game/body_shape.h's. In the figure's frame
// (x left, y up, z forward), as fractions of its height: the left one, the
// right mirrored.

#include "game/body_shape.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

const glm::vec3 figure_hanging_hand(0.212f, 0.46f, 0.0f);
// Slim, so arms frame the setup rather than hide it (owner, 2026-12-06).
inline constexpr float figure_arm_radius = 0.025f;
inline constexpr float figure_crouch_drop = 0.2f;
const glm::vec3 figure_lap_hand(0.12f, 0.48f, 0.18f);

// Where an arm `height` tall's elbow bends to reach from `shoulder` to
// `wrist` (world points): its upper arm and forearm each half the hanging
// arm's length, the elbow out towards `out` (square to the reach); straight
// when the wrist is that far or further.
inline glm::vec3 figure_elbow(const glm::vec3& shoulder, const glm::vec3& wrist, const glm::vec3& out, const float height) {
    const float half_arm = 0.5f * glm::length(figure_hanging_hand - figure_shoulder) * height;
    const glm::vec3 reach = wrist - shoulder;
    const float span = glm::length(reach);
    const glm::vec3 middle = 0.5f * (shoulder + wrist);
    if (span <= 1.0e-6f) { return middle; }
    const glm::vec3 along = reach / span;
    const glm::vec3 square = out - along * glm::dot(out, along);
    const float square_length = glm::length(square);
    if (square_length <= 1.0e-6f) { return middle; }
    const float bend = std::sqrt(std::max(0.0f, half_arm * half_arm - 0.25f * span * span));
    return middle + square / square_length * bend;
}
// Pushing against a cart: leaning in from the hips, each hand this far out
// from its shoulder at the cart's low side; as the cart rises (`lift`, 0 to
// 1, its tipping point) the body straightens and the hands push up with it.
inline constexpr float figure_push_bend_radians = 0.45f;
inline constexpr float figure_push_risen_bend_radians = 0.15f;
const glm::vec3 figure_push_reach(0.0f, -0.06f, 0.34f);
const glm::vec3 figure_push_risen_reach(0.0f, 0.1f, 0.3f);
inline float figure_push_bend(const float lift) {
    const float share = std::clamp(lift, 0.0f, 1.0f);
    return figure_push_bend_radians + (figure_push_risen_bend_radians - figure_push_bend_radians) * share;
}
inline glm::vec3 figure_push_hand(const float lift) {
    const float share = std::clamp(lift, 0.0f, 1.0f);
    return figure_push_reach + (figure_push_risen_reach - figure_push_reach) * share;
}
