#include "renderer/carried_clubs_overlay.h"

#include "game/text_ids.h"
#include "renderer/effect_shelf_layout.h"
#include "renderer/hud_boxes.h"
#include "renderer/pixel_font.h"
#include "renderer/pixel_icon_draw.h"

#include <algorithm>
#include <glm/geometric.hpp>

namespace {
constexpr float icon_pixels = 12.0f;
constexpr float row_pixels = 16.0f;
constexpr float gap_pixels = 2.0f;
// Two rows of effect squares and their seconds share this vertical span.
constexpr float shelf_pixels = 42.0f;
}

ui_rect carried_clubs_box(const overlay_grid& grid, const std::size_t count) {
    if (grid.width <= 0 || grid.height <= 0) { return {}; }
    const float height = std::max(shelf_pixels, static_cast<float>(count) * (row_pixels + gap_pixels) - gap_pixels);
    return rect_from_edges(.54f, .88f - effect_pixels(grid, height).y,
        .95f, .88f);
}

ui_rect carried_club_row_box(const overlay_grid& grid, const std::size_t count, const std::size_t row) {
    const auto box = carried_clubs_box(grid, count);
    const auto one = effect_pixels(grid, 1.0f);
    const float top = rect_top(box) - static_cast<float>(row) * (row_pixels + gap_pixels) * one.y;
    return rect_from_edges(rect_left(box), top - row_pixels * one.y, rect_right(box), top);
}

std::optional<std::size_t> carried_club_slot_at(const overlay_grid& grid,
    const std::vector<render_carried_club>& clubs, const glm::vec2 point) {
    if (grid.width <= 0 || grid.height <= 0) { return std::nullopt; }
    for (std::size_t i = 0; i < clubs.size(); ++i) {
        if (clubs[i].slot && rect_contains(carried_club_row_box(grid, clubs.size(), i), point)) { return clubs[i].slot; }
    }
    return std::nullopt;
}

void draw_carried_clubs(overlay_batch& batch, const text_assets& text, const std::vector<render_carried_club>& clubs) {
    if (batch.grid.width <= 0 || batch.grid.height <= 0) { return; }
    const auto one = effect_pixels(batch.grid, 1.0f);
    const auto& bright = find_text_style(text, style_club_in_hand);
    const auto& dim = find_text_style(text, style_club_carried);
    const float faded = std::clamp(glm::length(dim.color) / std::max(glm::length(bright.color), .001f), 0.0f, 1.0f);
    const auto label_box = [&](const std::size_t i) {
        const auto row = carried_club_row_box(batch.grid, clubs.size(), i);
        return rect_from_edges(rect_left(row) + (icon_pixels + 4.0f) * one.x,
            rect_bottom(row), rect_right(row), rect_top(row));
    };
    int scale = 0;
    for (std::size_t i = 0; i < clubs.size(); ++i) {
        const int fits = fit_text_scale(text.font, bright, clubs[i].name, label_box(i), batch.grid);
        scale = scale == 0 ? fits : std::min(scale, fits);
    }
    for (std::size_t i = 0; i < clubs.size(); ++i) {
        const auto& club = clubs[i];
        const ui_rect row = carried_club_row_box(batch.grid, clubs.size(), i);
        const glm::vec2 half = effect_pixels(batch.grid, icon_pixels) * .5f;
        const ui_rect icon{glm::vec2(rect_left(row) + half.x, row.center.y), half};
        // Burned in like the camcorder's own text, so it reads over cloud and dark alike.
        if (club.icon) { draw_pixel_icon(batch, *club.icon, icon, club.in_hand ? 1.0f : faded, true); }
        const auto& style = club.in_hand || club.marked ? bright : dim;
        draw_burned_in_layout(batch, text.font, layout_text_at_scale(text.font, style, club.name, label_box(i), batch.grid,
            std::max(bright.min_scale, scale)), style.color, find_text_style(text, style_burn_in_shadow).color);
    }
}
