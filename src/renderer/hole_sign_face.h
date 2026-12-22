#pragma once

// What is painted on a hole sign's upright face (game/hole_sign.h): the hole
// number, a map of the hole as it is played (hole_sign_map.h), its par and
// its length. Laid out with the overlay primitives and the pixel font on the
// face's own texel grid, then painted into a small texture once per course
// (overlay_raster.h), so its texels stay chunky in the scene. GL-free.

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "game/hole_sign.h"
#include "game/lighting_loader.h"
#include "game/play_area.h"
#include "game/text_assets.h"
#include "renderer/hole_sign_map.h"
#include "renderer/overlay_batch.h"
#include "renderer/pixel_font.h"
#include "renderer/ui_rect.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// The face texture's size in texels (the board's width and height, so its
// aspect is the board's: hole_sign tuning).
inline constexpr int hole_sign_face_width = 96;
inline constexpr int hole_sign_face_height = 160;
// A way board's face (game/way_sign.h) is this many texels high and as wide as
// its box's aspect, so every board has the same texel density and its
// lettering (one fixed scale, the way_sign_number style) the same size.
inline constexpr int way_sign_face_height = 24;

// A prop board's face is this many texels high, and as wide as its aspect.
inline constexpr int prop_board_face_height = 24;
// Empty texels round a prop board's label, inside its face.
inline constexpr int prop_board_margin = 3;

struct hole_sign_labels {
    std::string number;  // "HOLE 3"
    std::string par;     // "PAR 4"
    std::string length;  // "385M", in whole metres like the rangefinder
};

// A practice ground's bay says its number and the target's distance, no par.
hole_sign_labels make_hole_sign_labels(const text_assets& text, int hole_number, int par, int meters, bool practice);

// The box `width` x `height` texels whose top-left texel is (`left`, `top`),
// counted from the face's top-left corner, in the face's clip space.
ui_rect hole_sign_texels(int left, int top, int width, int height);

// A way board's face width in texels, for its box's half width and half height.
int way_sign_face_width(float half_width, float half_height);

// How `label` lies on a way board's face of `width` texels: always at the
// style's one scale; truncated only if the board is too short for it.
text_layout layout_way_sign_label(const text_assets& text, const std::string& label, int width);

// Sets `batch`'s grid to a way board's face of `width` texels and appends its
// painted panel and `label` (way_sign_label).
void draw_way_sign_face(overlay_batch& batch, const text_assets& text, const std::string& label, int width);

// Sets `batch`'s grid to `width` x `rows` texels and appends `label` in dark
// ink within `margin` texels of the edge, painted straight onto the board's
// own colour.
void draw_prop_board_face(overlay_batch& batch, const text_assets& text, const std::string& label, int width,
    const std::optional<glm::vec3>& ink = std::nullopt, int rows = prop_board_face_height,
    int margin = prop_board_margin);
// The face's width in texels for a board of this half size (its aspect), `rows` high.
int prop_board_face_width(const glm::vec2& board_half_size, int rows = prop_board_face_height);
// Whether `label` fits a board face `width` texels wide whole, at the smallest
// text scale: what draw_prop_board_face would not cut off with an ellipsis.
bool prop_board_label_fits(const text_assets& text, const std::string& label, int width);

// Sets `batch`'s grid to the face and appends the face over the board's
// wood: the painted panel, the labels and the map of `sign`'s hole (the
// course in `area` around it) in `inks`.
void draw_hole_sign_face(overlay_batch& batch,
                         const text_assets& text,
                         const hole_sign_labels& labels,
                         const play_area& area,
                         const hole_sign& sign,
                         const map_inks& inks);
