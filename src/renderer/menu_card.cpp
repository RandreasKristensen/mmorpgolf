#include "renderer/menu_card.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "game/text_ids.h"
#include "renderer/control_icons.h"
#include "renderer/pixel_font.h"
#include "renderer/pixel_icon_draw.h"
#include "renderer/terrain_palette.h"

namespace {
// UI pixels between a badge's icon and its words, and after its words.
constexpr float icon_gap_pixels = 2.0f;
constexpr float badge_gap_pixels = 7.0f;

const glm::vec3 map_background(0.028f, 0.034f, 0.030f);
const glm::vec3 map_frame(0.42f, 0.44f, 0.40f);
const glm::vec3 tee_mark(0.88f, 0.80f, 0.48f);
const glm::vec3 first_tee_mark(0.98f, 0.96f, 0.90f);
const glm::vec3 pin_mark(0.88f, 0.18f, 0.12f);

glm::vec3 patch_color(const ground_colors& ground, const material_zone_type type) {
    switch (type) {
    case material_zone_type::green:
        return terrain_material_color(ground, terrain_material::green);
    case material_zone_type::bunker:
        return terrain_material_color(ground, terrain_material::bunker);
    case material_zone_type::water:
        return terrain_material_color(ground, terrain_material::water);
    case material_zone_type::fairway:
        return terrain_material_color(ground, terrain_material::fairway);
    case material_zone_type::heavy_rough:
        return terrain_material_color(ground, terrain_material::heavy_rough);
    case material_zone_type::unknown:
        break;
    }
    return terrain_material_color(ground, terrain_material::rough);
}

// `polygon` (convex) cut to `box`, edge by edge (Sutherland-Hodgman).
std::vector<glm::vec2> clipped_to(std::vector<glm::vec2> polygon, const ui_rect& box) {
    const glm::vec2 low = box.center - box.half_size;
    const glm::vec2 high = box.center + box.half_size;
    for (int edge = 0; edge < 4 && !polygon.empty(); ++edge) {
        const int axis = edge % 2;
        const bool upper = edge >= 2;
        const float bound = upper ? high[axis] : low[axis];
        const auto inside = [&](const glm::vec2 point) { return upper ? point[axis] <= bound : point[axis] >= bound; };
        std::vector<glm::vec2> kept;
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const glm::vec2 a = polygon[i];
            const glm::vec2 b = polygon[(i + 1) % polygon.size()];
            if (inside(a)) {
                kept.push_back(a);
            }
            if (inside(a) != inside(b)) {
                kept.push_back(a + (b - a) * ((bound - a[axis]) / (b[axis] - a[axis])));
            }
        }
        polygon = std::move(kept);
    }
    return polygon;
}

// What of `polygon` lies in `box`, as a fan of triangles: the map is cut at
// its frame, as a printed map is.
void draw_clipped(overlay_batch& batch, std::vector<glm::vec2> polygon, const ui_rect& box, const glm::vec3 color,
                  const float alpha) {
    const std::vector<glm::vec2> kept = clipped_to(std::move(polygon), box);
    for (std::size_t i = 2; i < kept.size(); ++i) {
        draw_overlay_corner_quad(batch, kept[0], kept[i - 1], kept[i], kept[i], color, alpha);
    }
}

void draw_course_map(overlay_batch& batch, const render_course_preview& map, const ui_rect& box, const ground_colors& ground) {
    draw_overlay_quad(batch, box.center, box.half_size, terrain_material_color(ground, terrain_material::rough), 1.0f);
    draw_button_outline(batch, box.center, box.half_size, map_frame, 0.42f);
    const course_map_layout layout = course_card_map_layout(map, box, batch.grid);
    const glm::vec2 per_clip = pixels_per_clip(batch.grid);
    const glm::vec2 pixel = glm::vec2(1.0f) / per_clip;
    const auto at = [&](const glm::vec2 point) { return map_point(layout, glm::vec3(point.x, 0.0f, point.y)); };
    const auto dot = [&](const glm::vec2 center, const glm::vec2 half, const glm::vec3 color) {
        draw_clipped(batch, {center - half, glm::vec2(center.x + half.x, center.y - half.y), center + half,
                             glm::vec2(center.x - half.x, center.y + half.y)}, box, color, 0.94f);
    };
    // Printed tree crowns frame the map; they are decoration, not surveyed trees.
    const glm::vec3 trees = terrain_material_color(ground, terrain_material::heavy_rough) * 0.72f;
    for (int side = 0; side < 2; ++side) {
        for (int row = 0; row < 7; ++row) {
            const float x = side == 0 ? -0.88f : 0.88f;
            const float y = -0.84f + static_cast<float>(row) * 0.28f;
            const glm::vec2 center = box.center + box.half_size * glm::vec2(x, y);
            dot(center, pixel * glm::vec2(1.5f, 0.75f), trees);
            dot(center, pixel * glm::vec2(0.75f, 1.5f), trees);
        }
    }
    const glm::vec3 fairway = terrain_material_color(ground, terrain_material::fairway);
    for (const render_course_preview::ribbon& ribbon : map.fairways) {
        // Each piece of the line a band as wide as the fairway, worked out in
        // pixels so it is as wide whichever way it runs.
        const float half_width = std::max(0.5f, 0.5f * ribbon.width * layout.scale.y * per_clip.y);
        for (std::size_t i = 1; i < ribbon.points.size(); ++i) {
            const glm::vec2 a = map_point(layout, ribbon.points[i - 1]) * per_clip;
            const glm::vec2 b = map_point(layout, ribbon.points[i]) * per_clip;
            const float length = glm::length(b - a);
            if (length <= 0.0f) {
                continue;
            }
            const glm::vec2 side = glm::vec2(a.y - b.y, b.x - a.x) / length * half_width;
            draw_clipped(batch, {(a - side) / per_clip, (b - side) / per_clip, (b + side) / per_clip, (a + side) / per_clip}, box,
                         fairway, 0.82f);
        }
    }
    for (const render_course_preview::patch& patch : map.patches) {
        draw_clipped(batch, {at(patch.corners[0]), at(patch.corners[1]), at(patch.corners[2])}, box, patch_color(ground, patch.type),
                     0.82f);
    }
    for (const glm::vec3& pin : map.pins) {
        dot(map_point(layout, pin), pixel * 0.5f, pin_mark);
    }
    for (std::size_t i = map.tees.size(); i-- > 0;) {
        dot(map_point(layout, map.tees[i]), pixel * (i == 0 ? 1.0f : 0.5f), i == 0 ? first_tee_mark : tee_mark);
    }
}
}

ui_rect course_card_map_box(const ui_rect& inner) {
    return slice_x(inner, 0.0f, 0.17f);
}

course_map_layout course_card_map_layout(const render_course_preview& map, const ui_rect& box, const overlay_grid grid) {
    course_map_layout layout;
    layout.center = box.center;
    layout.half_size = box.half_size;
    // A pixel of frame and a pixel of air round the course.
    const glm::vec2 drawable = glm::max(box.half_size * 2.0f * pixels_per_clip(grid) - glm::vec2(4.0f), glm::vec2(1.0f));
    return fit_course_map(layout, map.outline, map.tees.empty() ? glm::vec3(0.0f) : map.tees.front(), drawable, grid);
}

course_card_line lay_out_course_card_line(const text_assets& text, const render_startup_tile& tile, const ui_rect& line,
                                          const overlay_grid grid) {
    course_card_line laid;
    const glm::vec2 pixel = glm::vec2(1.0f) / pixels_per_clip(grid);
    const text_style& style = find_text_style(text, style_card_detail);
    float x = rect_left(line);
    for (const render_tile_badge& badge : tile.badges) {
        const glm::vec2 half = glm::vec2(static_cast<float>(pixel_icon_width(badge.icon)),
                                         static_cast<float>(pixel_icon_height(badge.icon))) * pixel * 0.5f;
        laid.icons.push_back(ui_rect{glm::vec2(x + half.x, line.center.y), half});
        x += half.x * 2.0f + icon_gap_pixels * pixel.x;
        const ui_rect room = rect_from_edges(x, rect_bottom(line), std::max(x, rect_right(line)), rect_top(line));
        const text_layout words = layout_text(text.font, style, badge.label, room, grid);
        // A pixel more than the words, so laying them out again never cuts them.
        const float width = words.lines.empty() ? 0.0f : words.bounds.half_size.x * 2.0f + pixel.x;
        laid.labels.push_back(rect_from_edges(x, rect_bottom(line), std::min(x + width, rect_right(line)), rect_top(line)));
        x += width + badge_gap_pixels * pixel.x;
    }
    laid.rest = rect_from_edges(std::min(x, rect_right(line)), rect_bottom(line), rect_right(line), rect_top(line));
    return laid;
}

void draw_course_card(overlay_batch& batch, const text_assets& text, const render_startup_tile& tile, const ui_rect& inner,
                      const ground_colors& ground) {
    if (tile.course_map) {
        draw_course_map(batch, *tile.course_map, course_card_map_box(inner), ground);
    }
    const ui_rect lines = slice_x(inner, 0.20f, 1.0f);
    const ui_rect first = slice_y(lines, 0.0f, 0.5f);
    draw_label(batch, text.font, find_text_style(text, style_card_name), tile.title, slice_x(first, 0.0f, 0.46f));
    draw_label(batch, text.font, find_text_style(text, style_card_figures), tile.figures, slice_x(first, 0.46f, 1.0f));
    const ui_rect second = slice_y(lines, 0.5f, 1.0f);
    const course_card_line laid = lay_out_course_card_line(text, tile, second, batch.grid);
    const text_style& detail = find_text_style(text, style_card_detail);
    for (std::size_t i = 0; i < tile.badges.size(); ++i) {
        draw_pixel_icon(batch, tile.badges[i].icon, laid.icons[i]);
        draw_label(batch, text.font, detail, tile.badges[i].label, laid.labels[i]);
    }
    draw_label(batch, text.font, detail, tile.subtitle, laid.rest);
}
