#pragma once

// Two fingers on a touchpad are the right button held and dragged (owner,
// docs/gameplay_rules.md), everywhere, made here once so every right-button
// action takes the touchpad too: their travel is the mouse's (scaled so two
// fingers across setup.swipe_wheel_amount are a mouse's swipe_drag_counts),
// the right button is held while they move and for
// setup.touchpad_grace_seconds after (a touchpad cannot hold it, so a
// one-finger move then hovers), and it is always a drag, never a click. The
// mouse's own right button wins while it is used. Pure; GL-free.

#include "core/input.h"
#include "game/game_tuning.h"

struct touchpad_drag {
    float grace_left = 0.0f;  // seconds the right button stays held
    bool held = false;        // as of the last frame
};

input_state with_touchpad_drag(const input_state& keys, touchpad_drag& drag, const setup_tuning& setup, float dt);
