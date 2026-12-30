#pragma once

// The controls screen's page for one way to play: what each control does on
// foot, in a cart, over the ball, and in the menus, book and map, from en.json
// (each section's text lines "KEYS\tWHAT THEY DO", a line with no tab a
// subheading). GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"

// The ways to play the controls screen has a tab for, in its order.
enum class controls_scheme { mouse, touchpad, controller };
inline constexpr int controls_scheme_count = 3;

// The tabs' names, in controls_scheme order.
const char* controls_tab_text(controls_scheme scheme);

void draw_controls_map(overlay_batch& batch, const text_assets& text, controls_scheme scheme);
