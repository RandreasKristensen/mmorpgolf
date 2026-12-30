#pragma once

// The controls screen, shared by the main menu, settings and the pause menu:
// a tab for each way to play (renderer/controls_map.h), opened on the way last
// played and switched by Q/E or a click, so every page stays in reach.

#include "core/gamepad.h"
#include "core/input.h"
#include "core/startup_flow.h"
#include "game/text_assets.h"
#include "renderer/menu_overlay.h"

#include <vector>

// A frame played with `used` (`keys`, the keyboard and mouse alone): the
// controller, or the keyboard with the touchpad once its two fingers scroll,
// the mouse once its wheel turns or middle button clicks, else the pointer
// last told.
void note_controls_played(controls_played& played, input_device used, const input_state& keys);

void open_controls(startup_flow_state& state);
void update_controls_tab(startup_flow_state& state, const input_state& input, const menu_pointer& pointer,
                         std::vector<ui_sound>& sounds);
render_startup_menu make_controls_render_data(const startup_flow_state& state, const text_assets& text);
