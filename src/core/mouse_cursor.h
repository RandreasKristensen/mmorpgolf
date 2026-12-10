#pragma once

// The cursor drawn on the picture while the mouse is free
// (renderer/mouse_cursor_overlay.h) instead of the system's: the hand over
// anything a click works, the pointer elsewhere, in the cursor settings' size
// and colour. GL-free.

#include "game/cursor_art.h"
#include "game/settings.h"
#include "renderer/render_data.h"

#include <optional>
#include <vector>

#include <glm/vec2.hpp>

// `mouse` is the free mouse over the window (overlay clip space), nullopt
// while it is captured or elsewhere; the cursor is drawn exactly then.
std::optional<render_mouse_cursor> mouse_cursor_for(const cursor_art& art, const settings_values& values,
                                                    const std::vector<setting_definition>& definitions, const render_data& data,
                                                    const std::optional<glm::vec2>& mouse);
