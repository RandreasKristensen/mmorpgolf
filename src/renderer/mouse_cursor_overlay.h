#pragma once

// The mouse cursor (game/cursor_art.h), drawn last in the overlay so the TV
// bends it with what it points at: its hotspot is always on the UI pixel the
// hit tests use. GL-free.

#include "game/cursor_art.h"
#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

#include <glm/vec2.hpp>

struct render_mouse_cursor {
    glm::vec2 position{0.0f};  // the mouse, overlay clip space
    cursor_sprite sprite;      // coloured in
};

// The box the sprite fills: its hotspot pixel the UI pixel holding `position`.
ui_rect mouse_cursor_box(const render_mouse_cursor& cursor, const overlay_grid& grid);

void draw_mouse_cursor(overlay_batch& batch, const render_mouse_cursor& cursor);
