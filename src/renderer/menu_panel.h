#pragma once

// The divot the main menu's words stand in, dug out of the menu's grass and
// lit like the logo's ball (renderer/overlay_shading.h), and the ball on a tee
// that marks the selected word. Both are shaded in blocks of the words' font
// pixel. GL-free.

#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

// The divot under `words`, a little larger than it.
void draw_menu_divot(overlay_batch& batch, const ui_rect& words, int block);

// A ball on a tee standing left of a word: its right edge at `right` (clip x),
// centred on `middle` (clip y), in blocks of the word's font pixel `block`
// (target pixels).
void draw_tee_marker(overlay_batch& batch, float right, float middle, int block);
