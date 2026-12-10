#pragma once

// A course card in the tee book's list of courses: the course's small map at
// its left, then its name and figures over the time, weather and wind there
// (badges) and its remarks. GL-free.

#include "game/lighting_loader.h"
#include "game/text_assets.h"
#include "renderer/course_map_layout.h"
#include "renderer/menu_overlay.h"
#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

// The map's box in a card's `inner` box (the card less its margin).
ui_rect course_card_map_box(const ui_rect& inner);
// How the course lies in that box: turned and fitted as large as it goes.
course_map_layout course_card_map_layout(const render_course_preview& map, const ui_rect& box, overlay_grid grid);
// Where each badge's icon and words go on line two, and the subtitle after them.
struct course_card_line {
    std::vector<ui_rect> icons;
    std::vector<ui_rect> labels;
    ui_rect rest;
};
course_card_line lay_out_course_card_line(const text_assets& text, const render_startup_tile& tile, const ui_rect& line,
                                          overlay_grid grid);

// `tile` drawn in `inner`, its map in the `ground` colours.
void draw_course_card(overlay_batch& batch, const text_assets& text, const render_startup_tile& tile, const ui_rect& inner,
                      const ground_colors& ground);
