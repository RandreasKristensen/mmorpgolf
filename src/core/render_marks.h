#pragma once

// What play left on my place's ground, for the marker pass: each mark made by
// now draped on the ground as triangles by paint, the divots' turf
// (core/render_turf.h) and the rakes lying by bunkers. Not a static mesh: marks come and go, so they are drawn per frame.

#include "game/game_state.h"
#include "renderer/render_data.h"

void add_ground_marks(render_data& data, const game_state& game);
