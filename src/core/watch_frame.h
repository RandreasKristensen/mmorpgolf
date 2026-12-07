#pragma once

// Every golfer's wristwatch from the same body, gaze and action timeline.
// Digits are supplied by app from place_clock_text, alongside the hub clocks.
#include "game/game_state.h"
#include "renderer/render_data.h"

void add_watches(render_data& data, const game_state& game);
