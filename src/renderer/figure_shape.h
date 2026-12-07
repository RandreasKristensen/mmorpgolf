#pragma once

// The figure's drawn proportions (remote_avatar_batch.h draws it), shared
// with the dap's hand so my arm in first person is the figure's arm; its
// body and address posture are game/body_shape.h's. In the figure's frame
// (x left, y up, z forward), as fractions of its height: the left one, the
// right mirrored.

#include "game/body_shape.h"

#include <glm/vec3.hpp>

const glm::vec3 figure_hanging_hand(0.212f, 0.46f, 0.0f);
// Slim, so arms frame the setup rather than hide it (owner, 2026-12-06).
inline constexpr float figure_arm_radius = 0.025f;
inline constexpr float figure_crouch_drop = 0.2f;
const glm::vec3 figure_wheel_hand(0.08f, 0.57f, 0.22f);
const glm::vec3 figure_lap_hand(0.12f, 0.48f, 0.18f);
