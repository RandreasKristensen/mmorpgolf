#pragma once

// A golfer's body (owner, 2026-12-07): one shape for everyone, scaled to their
// height, 1.40 to 2.10 m (the height setting). The standard golfer, whose
// sizes the tuning gives, is camera.walking_eye_height * figure_height_scale
// tall; a golfer's scale is their height over that. Height is drawn and stood
// to, never a shot: a shot reads the standard golfer's stance
// (game/shot_simulation.h stance_ball_distance_meters).
//
// The figure's proportions are fractions of its height, in its frame (x left,
// y up, z forward), the left one; the renderer draws them
// (renderer/figure_shape.h) and address stands to them (game/address_view.h).

#include "physics/det_math.h"

#include <cstdint>

#include <glm/vec3.hpp>

inline constexpr float figure_height_scale = 1.08f;  // the figure's height over its walking eye height
inline constexpr int min_height_cm = 140;
inline constexpr int max_height_cm = 210;

inline constexpr float figure_head_height = 0.90f;
// Between the eyes, on the head's front: bent over the ball, where my eyes
// are at address, so the camera I aim through is my figure's.
const glm::vec3 figure_eye(0.0f, 0.905f, 0.04f);
const glm::vec3 figure_shoulder(0.168f, 0.78f, 0.0f);
const glm::vec3 figure_hanging_hand(0.212f, 0.46f, 0.0f);

// At address the golfer bends forward from the hips, a real setup's spine
// angle, the hips pushed back a little: everything above the hips turns about
// them. The standard golfer bends figure_address_bend_radians; a taller one
// more, a shorter one less (game/address_view.h address_posture).
inline constexpr float figure_hip_height = 0.46f;
inline constexpr float figure_address_bend_radians = 0.61f;  // about 35 degrees
inline constexpr float figure_address_hips_back = 0.05f;

// `local` (figure frame, fractions of the height) bent by `bend` radians.
inline glm::vec3 bent_at_hips(const glm::vec3& local, const float bend) {
    const float share = bend / figure_address_bend_radians;
    const glm::vec3 off = local - glm::vec3(0.0f, figure_hip_height, 0.0f);
    if (off.y < 0.0f) {
        return local - glm::vec3(0.0f, 0.0f, figure_address_hips_back * share * (local.y / figure_hip_height));
    }
    const float c = det_cos(bend);
    const float s = det_sin(bend);
    return glm::vec3(off.x, figure_hip_height + off.y * c - off.z * s, off.y * s + off.z * c - figure_address_hips_back * share);
}

// A height in whole centimetres, kept to the allowed range.
inline int clamped_height_cm(const int height_cm) {
    return height_cm < min_height_cm ? min_height_cm : height_cm > max_height_cm ? max_height_cm : height_cm;
}
