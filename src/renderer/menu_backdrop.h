#pragma once

// The menus look straight up from a fixed point in the current place.
// Only their camera and gameplay overlays change; sky, clock and weather stay live.

#include "renderer/render_data.h"

#include <glm/mat4x4.hpp>

void frame_menu_backdrop(render_data& data);
glm::mat4 menu_backdrop_view(const render_data& data);
