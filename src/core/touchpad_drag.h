#pragma once

// Two fingers on a touchpad are the right button held and dragged (owner,
// docs/gameplay_rules.md), everywhere, made here once so every right-button
// action takes the touchpad too. The right button is held while they move
// and for setup.touchpad_grace_seconds after (a touchpad cannot hold it), and
// it is always a drag, never a click. What their travel does depends on use:
// - drag: each gesture keeps to the axis it starts along. Sideways is the
//   mouse's travel (two fingers across setup.swipe_wheel_amount are a
//   mouse's swipe_drag_counts); up and down are whole steps, like the wheel
//   (the backswing at address). A mouse's right-drag never steps.
// - pointer (the right button frees the cursor): the mouse's travel both
//   ways, which app moves the cursor by; a one-finger move or a held left
//   button keeps it free setup.touchpad_cursor_grace_seconds, to click.
// - bag (looking into my bag): whole steps both ways, one axis a gesture.
// - map (the whole course map open): nothing here; key_bindings zooms the map
//   by their travel, and the cursor stays where it is.
// - map_zoomed: they drag the map (input_state::map_drag), or with Ctrl zoom
//   it. A gesture does to its end what it began as.
// The mouse's own right button wins while it is used. Pure; GL-free.

#include "core/input.h"
#include "game/game_tuning.h"

#include <glm/vec2.hpp>

enum class touchpad_use { drag, pointer, bag, map, map_zoomed };

enum class touchpad_axis { undecided, sideways, up_down };

struct touchpad_drag {
    float grace_left = 0.0f;  // seconds the right button stays held
    bool held = false;        // as of the last frame
    // This gesture's axis, its travel before the axis was decided, and the
    // part of a step its travel has made.
    touchpad_axis axis = touchpad_axis::undecided;
    glm::vec2 undecided_travel{0.0f};
    glm::vec2 step_travel{0.0f};
    bool drags_map = false;      // this gesture on the map drags it, else zooms
    float map_grace_left = 0.0f;  // until a pause ends that gesture
};

// The mouse's counts for a touchpad travel.
glm::vec2 touchpad_counts(glm::vec2 travel, const setup_tuning& setup);

input_state with_touchpad_drag(const input_state& keys, touchpad_drag& drag, const setup_tuning& setup,
                               touchpad_use use, float dt);
