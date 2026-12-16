#pragma once

// Whether this stroke is from a tee: shared by the client and ball row.
// A zero-stroke practice ball can have been dropped on the ground; warmup
// balls by greens are placed, never teed. Rule 6 permits reteeing on replay.
#include "game/relief.h"
#include "physics/vector_math.h"

inline bool teed_for_shot(const ball_kind kind, const int strokes, const int tee_mat,
    const relief_context& context, const glm::vec3& from) {
    if (kind == ball_kind::warmup) { return false; }
    if (context.available && context.previous_teed && !context.required &&
        horizontal_distance(from,context.previous) < 0.0001f) { return true; }
    return strokes == 0 && (kind == ball_kind::scored || tee_mat >= 0);
}
