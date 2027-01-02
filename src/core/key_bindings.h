#pragma once

// The one place keys and the mouse are bound to game actions. The controls
// screen's text in assets/interface/text/en.json ("controls.*") describes these
// bindings, and the controller's (core/gamepad.h): change them together.

#include "core/input.h"
#include "game/game_input.h"
#include "game/game_tuning.h"

#include <glm/vec2.hpp>

// How far the open course map is dragged this frame, in window pixels, right
// and down: by the left button held, or a gesture (input_state::map_drag).
glm::vec2 map_drag_pixels(const input_state& keys);

// `mouse_look_radians`: how far one count of mouse movement turns the look
// (0 while the mouse is not captured). The right button moved further than
// `setup.drag_threshold_counts` while held is a drag, else a click; the
// setup's swipe numbers size a swipe. In the bag the wheel chooses a bag
// head; E still selects among carried clubs.
game_input game_input_from_keys(const input_state& keys, float mouse_look_radians, const setup_tuning& setup,
                                bool bag_open = false, bool map_open = false);
