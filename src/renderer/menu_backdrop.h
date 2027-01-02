#pragma once

// The menus look out from a fixed point in the current place at the sky above
// its horizon: a level camera, its lens shifted up, so whatever falls comes
// straight down all over the picture. Only their
// camera and gameplay overlays change; sky, clock and weather stay live. The
// renderer draws it in the menu's own pixels (renderer::render_menu_sky).

#include "renderer/render_data.h"

#include <glm/mat4x4.hpp>

void frame_menu_backdrop(render_data& data);

// The scene's projection with the lens shifted up.
glm::mat4 menu_backdrop_projection(const glm::mat4& projection);

// The rain as the menu's big pixels show it: fewer, paler drops, blown only
// across the picture and never towards the eye.
render_streaks menu_rain(render_streaks rain);
