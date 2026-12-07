#pragma once

// The mouse freed to point at things on screen (owner, 2026-12-07): every
// screen toggled open frees it for as long as it is open (the menus, the
// book, my bag looked into), while views held open (the course map, the
// rangefinder) keep it captured. Elsewhere holding the right button while
// walking on foot or sat in either seat of a cart frees it for the effect
// shelf and the cart radio (the view stops turning, driving keys still
// drive), and letting go captures it again. The decision and what the look
// does around it are pure, so tests cover them; app only carries the state
// and calls set_mouse_captured. GL-free.

#include "game/game_state.h"

// Whether the cursor is freed this frame: the book is open or I look into my
// bag, or the right button is held while I am walking on foot or sat in a
// cart's seat in a round (not stepping in or out, not at address or in a
// swing, not in a menu, the pause, the results or the hub's screens).
bool wants_effect_cursor(const game_state& game, bool right_held, bool book_open);

// The cursor across frames: freed, and for the frames after it is captured
// again, the mouse's counts still hold the free cursor's travel (some arrives
// between the last poll and the capture), never a look.
struct effect_cursor_state {
    bool freed = false;
    int settle_frames = 0;
};

effect_cursor_state next_effect_cursor(const effect_cursor_state& previous, bool wants);

// The mouse's counts must not turn the look this frame.
bool look_blocked(const effect_cursor_state& state);
