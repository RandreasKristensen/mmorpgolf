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

// Slim, so arms frame the setup rather than hide it (owner, 2026-12-06).
inline constexpr float figure_arm_radius = 0.025f;
inline constexpr float figure_crouch_drop = 0.2f;
const glm::vec3 figure_lap_hand(0.12f, 0.48f, 0.18f);

// The left hand of a figure bent `bend` radians, hanging from its shoulder.
inline glm::vec3 figure_hanging_hand_at(const float bend) {
    return bent_at_hips(figure_shoulder, bend) + (figure_hanging_hand - figure_shoulder);
}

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
// Standing a tipped cart up (owner, 2026-12-28) as a log is cleaned and
// pressed, as the cart rises (`lift`, 0 to 1, its tipping point): squatting,
// bent low from the hips, under its lowest roof edge, the legs and back
// straighten to the clean, where the hands let go and turn over under that
// edge, still holding it, to press it up and away by figure_righting_press,
// leaning into it. Pushing an upright cart along is the press's end.
inline constexpr float figure_righting_clean = 0.45f;
inline constexpr float figure_righting_press = 0.6f;
inline constexpr float figure_push_low_bend_radians = 1.1f;
inline constexpr float figure_push_clean_bend_radians = 0.1f;
inline constexpr float figure_push_pressed_bend_radians = 0.25f;
// Taking hold, the figure settles into its pose (and my eyes with it) over this.
inline constexpr float figure_push_settle_seconds = 0.4f;
// My eyes go down with my head bent over a cart but only this share of the
// way forward, and look down as far as it is bent beyond the press's lean, so
// my hands under its edge stay in view.
inline constexpr float figure_push_eye_ahead_share = 0.25f;
// How far the knees dip again (a share of figure_crouch_drop) through the clean.
inline constexpr float figure_push_clean_dip = 0.3f;
const glm::vec3 figure_push_reach(0.0f, -0.06f, 0.34f);
const glm::vec3 figure_push_risen_reach(0.0f, 0.1f, 0.3f);
inline float figure_push_bend(const float lift) {
    const float share = std::clamp(lift, 0.0f, 1.0f);
    if (share < figure_righting_clean) {
        const float t = share / figure_righting_clean;
        const float eased = t * t * (3.0f - 2.0f * t);
        return figure_push_low_bend_radians + (figure_push_clean_bend_radians - figure_push_low_bend_radians) * eased;
    }
    const float pressed = std::clamp((share - figure_righting_press) / (1.0f - figure_righting_press), 0.0f, 1.0f);
    return figure_push_clean_bend_radians + (figure_push_pressed_bend_radians - figure_push_clean_bend_radians) * pressed;
}
inline float figure_push_crouch(const float lift) {
    const float share = std::clamp(lift, 0.0f, 1.0f);
    if (share < figure_righting_clean) {
        const float t = share / figure_righting_clean;
        return 1.0f - t * t * (3.0f - 2.0f * t);
    }
    const float clean = std::clamp((share - figure_righting_clean) / (figure_righting_press - figure_righting_clean), 0.0f, 1.0f);
    return figure_push_clean_dip * std::sin(3.14159265f * clean);
}
inline glm::vec3 figure_push_hand(const float lift) {
    const float share = std::clamp(lift, 0.0f, 1.0f);
    return figure_push_reach + (figure_push_risen_reach - figure_push_reach) * share;
}
