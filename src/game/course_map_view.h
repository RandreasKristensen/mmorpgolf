#pragma once

// How far into the open course map I have zoomed, and where: the wheel or a
// touchpad's two fingers up and down zoom it about the point under the
// cursor, from the whole course out to setup.map_zoom_most. Kept on the
// paper's own terms (-1..1 across and up its middle, the same at every
// window, course_map_layout.h), so the game needs no window or world mapping.
// Opening or closing the map shows the whole course again. Pure.

#include "game/game_tuning.h"

#include <optional>

#include <glm/vec2.hpp>

struct course_map_view {
    float zoom = 1.0f;          // 1: the whole paper
    glm::vec2 focus{0.0f};      // the paper point at the middle, unzoomed
};

// `view` zoomed by `factor` about `pointer` (where the cursor is on the paper
// as zoomed, -1..1; none: its middle): that point stays under the cursor,
// and the view never zooms out past the whole paper nor shows past its edge.
course_map_view zoomed_course_map(const course_map_view& view, float factor, const std::optional<glm::vec2>& pointer,
                                  const setup_tuning& tuning);

// The factor a frame's wheel notches (away: in) and touchpad travel (scroll
// units, away: in) zoom by.
float course_map_zoom_factor(int notches, float travel, const setup_tuning& tuning);
