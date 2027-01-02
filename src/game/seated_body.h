#pragma once

// How a golfer of any height sits in a cart: the thighs on its cushion, the
// feet on its floor, and one too tall for the roof hunched under it, never
// shrunk (owner, 2026-12-31). The figure, its arms, my eyes and what is held
// at the mouth all read it. In the figure's frame (body_shape.h), fractions
// of its height. Drawn and seen from only. Pure.

#include "game/game_tuning.h"

#include <glm/vec3.hpp>

struct seated_posture {
    float rise = 0.0f;  // the hips up onto the cushion from where the standard golfer's are
    float back = 0.0f;  // and back on it, or forward when below 0
    float lean = 0.0f;  // the back forward from the hips (radians), the head kept level
    float tuck = 0.0f;  // the head drawn down between the shoulders
    // The left leg, the right mirrored: from the hip to the knee and the
    // foot's middle; until posed, about the standard golfer's.
    glm::vec3 hip{0.07f, 0.45f, 0.0f};
    glm::vec3 knee{0.07f, 0.45f, 0.24f};
    glm::vec3 foot{0.07f, 0.25f, 0.27f};
};

// For a golfer `scale` times the standard's height.
seated_posture posture_seated(float scale, const game_tuning& tuning);

// `local` of the standing figure, from the hips up, where the posture has it
// with the torso turned `twist` on the seat (radians, left positive).
glm::vec3 seated_point(const glm::vec3& local, const seated_posture& posture, float twist);
// A point resting on the standard golfer's thighs, on these ones.
glm::vec3 seated_lap_point(const glm::vec3& local, const seated_posture& posture);

// My eyes from the point under the seat, for a figure `height` tall facing `yaw`.
glm::vec3 seated_eye_offset(const seated_posture& posture, float twist, float yaw, float height);
