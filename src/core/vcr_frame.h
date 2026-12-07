#pragma once

// What the camcorder and the VCR add to a frame (render_vcr): the VCR's PLAY
// tag in the menus and the visual tour and PAUSE tag while the game is paused.
// Results hold the picture; menu skies keep moving. Also the place's clock as written on its boards and the
// wristwatch: never the real time. Looks only; nothing in the game reads it.
// GL-free.

#include "core/sky_frame.h"
#include "game/game_state.h"
#include "game/text_assets.h"
#include "renderer/render_data.h"

#include <cstdint>
#include <string>

// The time at `game_day` on a clock `utc_offset_hours` ahead of UTC, as a
// 12-hour clock.
std::string clock_time_text(const text_assets& text, double game_day, double utc_offset_hours);

// The time the place's clock shows this frame (the hub's clocks write it on
// their boards): never the real time.
std::string place_clock_text(const text_assets& text, const game_state& game, const sky_controls& controls,
                             std::int64_t local_unix_ms);

struct vcr_signals {
    bool in_menu = false;    // the startup menus
    bool paused = false;     // the pause menu or the round's results
    bool touring = false;    // the visual tour: PLAY over the course
};

render_vcr make_render_vcr(const vcr_signals& signals);
