#pragma once

// Every golfer's wristwatch from the same body, gaze and action timeline,
// their compasses held up, and their hands: the watch's fist at the end of every
// arm no other path gives a hand (renderer/figure_arms.h). Digits are supplied by app from
// place_clock_text, alongside the hub clocks.
#include "game/game_state.h"
#include "renderer/render_data.h"

void add_watches(render_data& data, const game_state& game);
