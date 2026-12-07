#pragma once

// The swing dial over the ball, bottom right: a mirrored half clock, 6 down,
// 9 right and 12 up, its straight edge on the left through the pivot. The
// lower half is fuller than the top. Hour marks with half-hour ticks (7:30, 9,
// 10:30 are the wedge lengths golfers count), the dialled backswing filled
// along the track with a notch at its top, the on-time window as a band round
// that notch, overswing past 12 in a warning tone, and the club as the hand:
// neutral while it rises, green inside the window, red once late, blue struck
// early. Its look is a style, so other dials can be added; every style shows
// the same, none more. The putter has no dial. GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"
#include "renderer/ui_rect.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// Where the dial is drawn on `grid`, for the HUD to stay clear of.
ui_rect swing_dial_box(const swing_dial_style& style, overlay_grid grid);

void draw_swing_dial(overlay_batch& batch, const text_assets& text, const render_swing_dial& dial,
                     const swing_dial_style& style);
