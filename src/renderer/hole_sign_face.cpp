#include "renderer/hole_sign_face.h"

#include "game/text_ids.h"
#include "renderer/pixel_font.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>

namespace {
const glm::vec3 panel_paint(0.09f, 0.20f, 0.12f);

// Face layout in texels from the top-left corner: the painted panel inside a
// wood frame, the number on top, the map (hole_sign_map.h) in a one-texel
// light frame, par and length side by side below.
constexpr int frame_texels = 3;
constexpr int number_top = 5;
constexpr int number_height = 13;
constexpr int detail_top = 143;
constexpr int detail_height = 11;
}

hole_sign_labels make_hole_sign_labels(const text_assets& text, const int hole_number, const int par, const int meters,
                                       const bool practice) {
    return hole_sign_labels{
        format_text(text, practice ? text_hole_sign_bay : text_hole_sign_number, {{"hole", std::to_string(hole_number)}}),
        practice ? lookup_text(text, text_hole_sign_target) : format_text(text, text_hole_sign_par, {{"par", std::to_string(par)}}),
        format_text(text, text_hole_sign_length, {{"meters", std::to_string(meters)}}),
    };
}

ui_rect hole_sign_texels(const int left, const int top, const int width, const int height) {
    const float texel_x = 2.0f / static_cast<float>(hole_sign_face_width);
    const float texel_y = 2.0f / static_cast<float>(hole_sign_face_height);
    return rect_from_edges(-1.0f + static_cast<float>(left) * texel_x,
                           1.0f - static_cast<float>(top + height) * texel_y,
                           -1.0f + static_cast<float>(left + width) * texel_x,
                           1.0f - static_cast<float>(top) * texel_y);
}

int way_sign_face_width(const float half_width, const float half_height) {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(way_sign_face_height) * half_width / std::max(half_height, 0.001f))));
}

namespace {
// The painted panel inside the wood frame, which the label fills.
ui_rect way_sign_panel(const int face_width) {
    const float texel_x = 2.0f / static_cast<float>(face_width);
    const float texel_y = 2.0f / static_cast<float>(way_sign_face_height);
    return rect_from_edges(-1.0f + frame_texels * texel_x, -1.0f + frame_texels * texel_y, 1.0f - frame_texels * texel_x,
                           1.0f - frame_texels * texel_y);
}
}

text_layout layout_way_sign_label(const text_assets& text, const std::string& label, const int face_width) {
    return layout_text(text.font, find_text_style(text, style_way_sign_number), label, way_sign_panel(face_width),
                       overlay_grid{face_width, way_sign_face_height});
}

void draw_way_sign_face(overlay_batch& batch, const text_assets& text, const std::string& label, const int face_width) {
    batch.grid = overlay_grid{face_width, way_sign_face_height};
    const ui_rect panel = way_sign_panel(face_width);
    draw_overlay_quad(batch, panel.center, panel.half_size, panel_paint);
    draw_text_layout(batch, text.font, layout_way_sign_label(text, label, face_width), find_text_style(text, style_way_sign_number).color);
}

namespace {
ui_rect prop_board_label_box(const int width, const int rows, const int margin) {
    const float texel_x = 2.0f / static_cast<float>(width);
    const float texel_y = 2.0f / static_cast<float>(rows);
    return rect_from_edges(-1.0f + margin * texel_x, -1.0f + margin * texel_y, 1.0f - margin * texel_x, 1.0f - margin * texel_y);
}
}

void draw_prop_board_face(overlay_batch& batch, const text_assets& text, const std::string& label, const int width,
    const std::optional<glm::vec3>& ink, const int rows, const int margin) {
    batch.grid = overlay_grid{width, rows};
    const text_style& style = find_text_style(text, style_prop_board);
    const text_style& inked = ink ? with_color(style, *ink) : style;
    const ui_rect box = prop_board_label_box(width, rows, margin);
    draw_label(batch, text.font, inked, label, box);
}

int prop_board_face_width(const glm::vec2& board_half_size, const int rows) {
    const float aspect = board_half_size.x / std::max(board_half_size.y, 0.001f);
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(rows) * aspect)));
}

bool prop_board_label_fits(const text_assets& text, const std::string& label, const int width) {
    return !layout_text(text.font, find_text_style(text, style_prop_board), label, prop_board_label_box(width, prop_board_face_height, prop_board_margin),
                        overlay_grid{width, prop_board_face_height}).truncated;
}

void draw_hole_sign_face(overlay_batch& batch,
                         const text_assets& text,
                         const hole_sign_labels& labels,
                         const play_area& area,
                         const hole_sign& sign,
                         const map_inks& inks) {
    batch.grid = overlay_grid{hole_sign_face_width, hole_sign_face_height};
    const ui_rect panel = hole_sign_texels(frame_texels, frame_texels, hole_sign_face_width - frame_texels * 2,
                                           hole_sign_face_height - frame_texels * 2);
    draw_overlay_quad(batch, panel.center, panel.half_size, panel_paint);

    const ui_rect paper = hole_sign_texels(hole_sign_map_left - 1, hole_sign_map_top - 1, hole_sign_map_width + 2,
                                           hole_sign_map_height + 2);
    draw_overlay_quad(batch, paper.center, paper.half_size, inks.paper);
    draw_hole_sign_map(batch, text, area, sign, inks);

    const int label_width = hole_sign_face_width - frame_texels * 2;
    const int detail_width = label_width / 2;
    draw_label(batch, text.font, find_text_style(text, style_hole_sign_number), labels.number,
               hole_sign_texels(frame_texels, number_top, label_width, number_height));
    draw_label(batch, text.font, find_text_style(text, style_hole_sign_detail), labels.par,
               hole_sign_texels(frame_texels, detail_top, detail_width, detail_height));
    draw_label(batch, text.font, find_text_style(text, style_hole_sign_detail), labels.length,
               hole_sign_texels(frame_texels + detail_width, detail_top, label_width - detail_width, detail_height));
}

