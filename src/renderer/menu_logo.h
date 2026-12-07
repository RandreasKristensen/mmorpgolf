#pragma once

// The title logo, drawn by code into the overlay: the game's name in white
// letters standing in a gentle hill of grass across the screen, their feet sunk
// in it, each O a golf ball, lit from the upper left. The grass is one texture
// of blades for the hill and all the ground below it. Everything is shaded in
// blocks of the menu text's font pixel; the name is text (menu.logo.name).
// GL-free.

#include <string>
#include <vector>

#include "game/pixel_font_data.h"
#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

inline const ui_rect title_logo_box = rect_from_edges(-0.95f, 0.14f, 0.95f, 0.98f);

struct menu_logo_letter {
    ui_rect face;          // the letter as drawn, before the grass covers its foot (clip space)
    float ground = 0.0f;   // clip y of the hill's grass line under its middle
    bool ball = false;     // an O, drawn as a golf ball
};

struct menu_logo_layout {
    int block = 0;                          // target pixels per shading block
    int font_block = 0;                     // blocks per font pixel of the name
    std::vector<menu_logo_letter> letters;  // left to right
    float grass_line = 0.0f;                // clip y of the hill's foot: the box's bottom
    ui_rect bounds;                         // the letters with their edges and sides
};

// The name as large as fits `box` in whole font pixels, standing on a hill
// whose foot is the box's bottom edge, in blocks of `block` target pixels.
menu_logo_layout layout_menu_logo(const pixel_font_data& font, const std::string& name, const ui_rect& box,
                                  const overlay_grid& grid, int block);

// The grass from the hill under `box` down to the bottom of the picture,
// across its whole width; drawn before the logo.
void draw_menu_ground(overlay_batch& batch, const ui_rect& box, int block);
void draw_menu_logo(overlay_batch& batch, const text_assets& text, const ui_rect& box, int block);
