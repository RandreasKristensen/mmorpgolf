#pragma once

// Small overlay pictures painted pixel by pixel (the main menu's ball, ground,
// divot and tee): a function gives each target pixel's colour, and runs of one
// colour along a row become one quad. Shading is in flat bands, as pixel art is
// drawn, and everything is lit by one light from the upper left, so the pieces
// look like one lit scene. Also the menu's palette. GL-free.

#include <functional>
#include <optional>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "renderer/overlay_batch.h"

namespace menu_palette {
inline const glm::vec3 grass(0.184f, 0.361f, 0.141f);
inline const glm::vec3 grass_edge(0.09f, 0.23f, 0.08f);  // the logo's letter edges too
inline const glm::vec3 ball_lit(0.97f, 0.97f, 0.93f);
inline const glm::vec3 ball_shade(0.50f, 0.53f, 0.50f);
}  // namespace menu_palette

// The light: in 3D (z out of the screen, y up) and on screen (y down), both
// pointing at it.
glm::vec3 menu_light();
glm::vec2 menu_light_on_screen();

// Each target pixel's colour, or none to leave it; pixels from the top-left.
using pixel_shader = std::function<std::optional<glm::vec3>(glm::ivec2 pixel)>;
// Paints the pixels from `min` up to, not including, `max`, clipped to the grid,
// in square blocks of `block` target pixels (the menu text's font pixel), lined
// up across the screen; `shade` is asked once per block, at its middle pixel.
void draw_pixel_runs(overlay_batch& batch, glm::ivec2 min, glm::ivec2 max, int block, const pixel_shader& shade);

// `amount` (0 to 1) in `bands` flat steps from `dark` to `lit`.
glm::vec3 banded(float amount, int bands, glm::vec3 dark, glm::vec3 lit);
// The light on a sphere at `offset` from its centre in radii (y down): 0 to 1,
// diffuse with a highlight; 0 outside it.
float sphere_light(glm::vec2 offset);
// How a slope facing `facing` (on screen, y down, any length up to 1) is lit,
// -1 facing away from the light to 1 facing it.
float slope_light(glm::vec2 facing);
