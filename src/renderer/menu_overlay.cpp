#include "renderer/menu_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <glm/common.hpp>

#include "game/text_ids.h"
#include "renderer/control_icons.h"
#include "renderer/controls_map.h"
#include "renderer/menu_logo.h"
#include "renderer/menu_panel.h"
#include "renderer/pixel_icon_draw.h"
#include "renderer/pixel_font.h"
#include "renderer/terrain_palette.h"
#include "renderer/settings_search_box.h"

namespace {
glm::vec3 thumbnail_zone_color(const ground_colors& ground, const material_zone_type type) {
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

glm::vec2 thumbnail_world_point(const glm::vec3& point, const bool rotate_long_axis) {
    if (rotate_long_axis) {
        return glm::vec2(point.z, -point.x);
    }
    return glm::vec2(point.x, point.z);
}

void expand_preview_bounds(const glm::vec2& point, glm::vec2& min_point, glm::vec2& max_point) {
    min_point.x = std::min(min_point.x, point.x);
    min_point.y = std::min(min_point.y, point.y);
    max_point.x = std::max(max_point.x, point.x);
    max_point.y = std::max(max_point.y, point.y);
}

glm::vec2 preview_point(const glm::vec3& point,
                        const glm::vec2& center,
                        const glm::vec2& half_size,
                        const glm::vec2& min_point,
                        const float scale,
                        const bool rotate_long_axis) {
    const glm::vec2 world = thumbnail_world_point(point, rotate_long_axis);
    return center + glm::vec2((world.x - min_point.x) * scale - half_size.x,
                              (world.y - min_point.y) * scale - half_size.y);
}

void draw_hole_thumbnail(overlay_batch& batch,
                         const render_hole_preview& preview,
                         const glm::vec2 center,
                         const glm::vec2 half_size,
                         const ground_colors& ground) {
    draw_overlay_quad(batch, center, half_size, glm::vec3(0.028f, 0.034f, 0.030f), 0.96f);
    draw_button_outline(batch, center, half_size, glm::vec3(0.42f, 0.44f, 0.40f), 0.42f);

    glm::vec2 raw_min(preview.tee_position.x, preview.tee_position.z);
    glm::vec2 raw_max = raw_min;
    expand_preview_bounds(glm::vec2(preview.pin_position.x, preview.pin_position.z), raw_min, raw_max);
    for (const glm::vec3& point : preview.control_points) {
        expand_preview_bounds(glm::vec2(point.x, point.z), raw_min, raw_max);
    }
    for (const material_zone& zone : preview.material_zones) {
        const glm::vec2 extent = zone_half_extent(zone);
        expand_preview_bounds(glm::vec2(zone.center.x, zone.center.z) + extent, raw_min, raw_max);
        expand_preview_bounds(glm::vec2(zone.center.x, zone.center.z) - extent, raw_min, raw_max);
    }

    const bool rotate_long_axis = (raw_max.y - raw_min.y) > (raw_max.x - raw_min.x);
    glm::vec2 min_point = thumbnail_world_point(preview.tee_position, rotate_long_axis);
    glm::vec2 max_point = min_point;
    expand_preview_bounds(thumbnail_world_point(preview.pin_position, rotate_long_axis), min_point, max_point);
    for (const glm::vec3& point : preview.control_points) {
        expand_preview_bounds(thumbnail_world_point(point, rotate_long_axis), min_point, max_point);
    }
    for (const material_zone& zone : preview.material_zones) {
        const glm::vec2 extent = zone_half_extent(zone);
        const glm::vec3 corner(extent.x, 0.0f, extent.y);
        expand_preview_bounds(thumbnail_world_point(zone.center + corner, rotate_long_axis), min_point, max_point);
        expand_preview_bounds(thumbnail_world_point(zone.center - corner, rotate_long_axis), min_point, max_point);
    }

    const glm::vec2 span = glm::max(max_point - min_point, glm::vec2(1.0f));
    const glm::vec2 inset_half = half_size * 0.82f;
    const float scale = std::min((inset_half.x * 2.0f) / span.x, (inset_half.y * 2.0f) / span.y);
    const glm::vec2 padded_min = min_point - (glm::vec2(inset_half.x * 2.0f, inset_half.y * 2.0f) / scale - span) * 0.5f;

    if (preview.control_points.size() >= 2) {
        const float fairway_width = std::max(0.010f, preview.fairway_width * scale * 0.35f);
        for (std::size_t i = 1; i < preview.control_points.size(); ++i) {
            const glm::vec2 a = preview_point(preview.control_points[i - 1], center, inset_half, padded_min, scale, rotate_long_axis);
            const glm::vec2 b = preview_point(preview.control_points[i], center, inset_half, padded_min, scale, rotate_long_axis);
            draw_overlay_segment(batch, a, b, fairway_width, terrain_material_color(ground, terrain_material::fairway), 0.82f);
            draw_overlay_segment(batch, a, b, 0.006f, glm::vec3(0.62f, 0.78f, 0.38f), 0.55f);
        }
    }

    // Fairways first, under the rest; each zone its outline's triangles.
    for (const bool fairways : {true, false}) {
        for (const material_zone& zone : preview.material_zones) {
            if ((zone.type == material_zone_type::fairway) != fairways) {
                continue;
            }
            const glm::vec3 color = thumbnail_zone_color(ground, zone.type);
            const auto at = [&](const glm::vec2& point) {
                return preview_point(glm::vec3(point.x, 0.0f, point.y), center, inset_half, padded_min, scale, rotate_long_axis);
            };
            for (const auto& [a, b, c] : zone_triangles(zone)) {
                draw_overlay_corner_quad(batch, at(a), at(b), at(c), at(c), color, 0.64f);
            }
        }
    }

    const glm::vec2 tee = preview_point(preview.tee_position, center, inset_half, padded_min, scale, rotate_long_axis);
    const glm::vec2 pin = preview_point(preview.pin_position, center, inset_half, padded_min, scale, rotate_long_axis);
    draw_overlay_quad(batch, tee, glm::vec2(0.014f), glm::vec3(0.88f, 0.80f, 0.48f), 0.94f);
    draw_overlay_quad(batch, pin, glm::vec2(0.012f, 0.028f), glm::vec3(0.88f, 0.18f, 0.12f), 0.94f);
}

// The form screens' message line, field and code, above their tiles.
const ui_rect message_box{glm::vec2(0.0f, 0.49f), glm::vec2(0.72f, 0.06f)};
const ui_rect field_box{glm::vec2(0.0f, 0.20f), glm::vec2(0.42f, 0.09f)};
const ui_rect code_box{glm::vec2(0.0f, 0.20f), glm::vec2(0.50f, 0.14f)};
// The main menu's logo over its words, and its status line under its icons.
const ui_rect main_message_box{glm::vec2(0.0f, -0.94f), glm::vec2(0.72f, 0.04f)};

text_layout main_word_layout(const overlay_batch& batch, const text_assets& text, const render_startup_menu& menu,
                             const std::size_t index) {
    const int count = static_cast<int>(menu.tiles.size());
    const ui_rect box{startup_tile_center(menu.screen, static_cast<int>(index), count),
                      startup_tile_half_size(menu.screen, count, static_cast<int>(index))};
    return layout_text(text.font, find_text_style(text, style_tile_label), menu.tiles[index].title, box, batch.grid);
}

// Room left of a word for the selected word's tee (clip x), from its font
// pixel: the tee is six wide, and three more clear it of the word.
float tee_room(const overlay_batch& batch, const int cell) {
    return static_cast<float>(9 * cell) * 2.0f / static_cast<float>(std::max(1, batch.grid.width));
}

// The main menu's font pixel, which its ground, divot, tee and ball are shaded in.
int main_block(const overlay_batch& batch, const text_assets& text, const render_startup_menu& menu) {
    return menu.tiles.empty() ? 0 : main_word_layout(batch, text, menu, 0).scale;
}

// What the main menu's words cover, with room for the tee on either side.
ui_rect main_words_box(const overlay_batch& batch, const text_assets& text, const render_startup_menu& menu) {
    glm::vec2 low(1.0f);
    glm::vec2 high(-1.0f);
    int cell = 1;
    for (std::size_t i = 0; i < std::min<std::size_t>(3U, menu.tiles.size()); ++i) {
        const text_layout words = main_word_layout(batch, text, menu, i);
        low = glm::min(low, words.bounds.center - words.bounds.half_size);
        high = glm::max(high, words.bounds.center + words.bounds.half_size);
        cell = std::max(cell, words.scale);
    }
    const ui_rect covered{0.5f * (low + high), glm::max(0.5f * (high - low), glm::vec2(0.0f))};
    return inset_rect(covered, glm::vec2(-tee_room(batch, cell), 0.0f));
}
}

void draw_startup_menu(overlay_batch& batch, const text_assets& text, const render_startup_menu& menu,
                       const ground_colors& ground) {
    if (menu.screen == startup_menu_screen::none) {
        return;
    }
    const bool word_menu = menu.screen == startup_menu_screen::main || menu.screen == startup_menu_screen::pause;

    // The main menu stands on its grass, the course clear above it; other
    // screens dim what is behind them.
    const int block = menu.screen == startup_menu_screen::main ? main_block(batch, text, menu) : 0;
    if (menu.screen == startup_menu_screen::main) {
        draw_menu_ground(batch, title_logo_box, block);
        if (!menu.tiles.empty()) { draw_menu_divot(batch, main_words_box(batch, text, menu), block); }
    } else {
        draw_overlay_quad(batch, glm::vec2(0.0f), glm::vec2(1.0f), glm::vec3(0.0f, 0.0f, 0.0f), 0.72f);
    }
    if (menu.screen == startup_menu_screen::main) {
        draw_menu_logo(batch, text, title_logo_box, block);
    } else {
        draw_label(batch, text.font, find_text_style(text, style_title), menu.title, ui_rect{glm::vec2(0.0f, 0.80f), glm::vec2(0.78f, 0.10f)});
    }
    for (std::size_t i = 0; i < menu.tabs.size(); ++i) {
        const ui_rect tab = startup_tab_box(static_cast<int>(i), static_cast<int>(menu.tabs.size()));
        const bool selected = static_cast<int>(i) == menu.selected_tab;
        const text_style& tab_style = find_text_style(text, style_menu_tab);
        draw_label(batch, text.font, selected ? with_color(tab_style, find_text_style(text, style_title).color) : tab_style,
            menu.tabs[i], tab);
        if (selected) {
            draw_overlay_quad(batch, glm::vec2(tab.center.x, rect_bottom(tab)), glm::vec2(tab.half_size.x, 0.003f),
                find_text_style(text, style_title).color, 0.8f);
        }
    }
    const bool book = menu.screen == startup_menu_screen::tee_book || menu.screen == startup_menu_screen::course_book;
    const ui_rect subtitle_box{glm::vec2(0.0f, book ? 0.62f : 0.66f), glm::vec2(0.76f, book ? 0.07f : 0.045f)};
    const text_style& message_style = find_text_style(text, menu.severity == message_severity::error ? style_error : style_subtitle);
    if (startup_is_picker(menu.screen) && !book && !menu.message.empty()) {
        draw_label(batch, text.font, message_style, menu.message, subtitle_box);
    } else {
        draw_label(batch, text.font, find_text_style(text, style_subtitle), menu.subtitle, subtitle_box);
        if (!menu.message.empty()) {
            const ui_rect status_box = !menu.tabs.empty() ? settings_search_box()
                : book ? ui_rect{glm::vec2(0,0.49f),glm::vec2(.76f,.04f)}
                : menu.screen == startup_menu_screen::main ? main_message_box : message_box;
            draw_label(batch, text.font, message_style, menu.message, status_box);
        }
    }
    if (menu.field) {
        draw_text_input(batch, text.font, find_text_style(text, style_input), *menu.field, field_box, menu.cursor_time);
    }
    if (!menu.code.empty()) {
        draw_label(batch, text.font, find_text_style(text, style_link_code), menu.code,
            menu.screen == startup_menu_screen::account ? ui_rect{glm::vec2(0.0f, 0.08f), glm::vec2(0.5f, 0.10f)} : code_box);
    }
    if (!menu.body.empty()) {
        draw_label(batch, text.font, find_text_style(text, style_licence_body), menu.body,
            rect_from_edges(-0.80f, -0.57f, 0.80f, 0.55f));
    }

    if (menu.screen == startup_menu_screen::help) {
        draw_controls_map(batch, text);
    }

    const int tile_count = static_cast<int>(menu.tiles.size());
    const glm::vec2 tile_half = startup_tile_half_size(menu.screen, tile_count);
    for (std::size_t i = 0; i < menu.tiles.size(); ++i) {
        const render_startup_tile& tile = menu.tiles[i];
        const ui_rect tile_box{startup_tile_center(menu.screen, static_cast<int>(i), tile_count),
            startup_tile_half_size(menu.screen, tile_count, static_cast<int>(i))};
        if (word_menu) {
            if (i < 3U) {
                const text_style& label = find_text_style(text, style_tile_label);
                draw_label(batch, text.font, tile.selected ? with_color(label, find_text_style(text, style_title).color) : label,
                    tile.title, tile_box);
                if (tile.selected && menu.screen == startup_menu_screen::main) {
                    const text_layout words = main_word_layout(batch, text, menu, i);
                    draw_tee_marker(batch, rect_left(words.bounds) - tee_room(batch, words.scale) / 3.0f, words.bounds.center.y,
                                    words.scale);
                }
            } else {
                if (tile.icon && batch.grid.width > 0 && batch.grid.height > 0) {
                    const float pixels = menu.screen == startup_menu_screen::main ? 20.0f : 26.0f;
                    const glm::vec2 half(pixels / static_cast<float>(batch.grid.width), pixels / static_cast<float>(batch.grid.height));
                    draw_pixel_icon(batch, *tile.icon, ui_rect{tile_box.center, half}, tile.selected ? 1.0f : 0.60f);
                }
                if (tile.selected) {
                    draw_label(batch, text.font, find_text_style(text, style_menu_tab), tile.title,
                        ui_rect{tile_box.center + glm::vec2(0.0f, -0.12f), glm::vec2(0.20f, 0.04f)});
                }
            }
            continue;
        }
        if (tile.heading) {
            draw_label(batch, text.font, find_text_style(text, style_heading), tile.title, inset_rect(tile_box, tile_half * glm::vec2(0.08f, 0.10f)));
            continue;
        }
        const glm::vec3 panel_color = tile.selected ? glm::vec3(0.20f, 0.16f, 0.065f) : glm::vec3(0.070f, 0.075f, 0.075f);
        const glm::vec3 outline = tile.selected ? glm::vec3(0.94f, 0.72f, 0.22f) : glm::vec3(0.50f, 0.52f, 0.48f);
        draw_overlay_quad(batch, tile_box.center, tile_box.half_size, panel_color, tile.selected ? 0.94f : 0.76f);
        draw_button_outline(batch, tile_box.center, tile_box.half_size, outline, tile.selected ? 0.94f : 0.44f);

        const ui_rect inner = inset_rect(tile_box, tile_half * glm::vec2(0.08f, 0.10f));
        if (tile.preview && menu.screen == startup_menu_screen::course_book) {
            const ui_rect thumbnail = slice_x(inner, 0.0f, 0.17f);
            draw_hole_thumbnail(batch, *tile.preview, thumbnail.center, thumbnail.half_size, ground);
            const ui_rect lines = slice_x(inner, 0.20f, 1.0f);
            const ui_rect first = slice_y(lines, 0.0f, 0.5f);
            draw_label(batch, text.font, find_text_style(text, style_card_name), tile.title, slice_x(first, 0.0f, 0.46f));
            draw_label(batch, text.font, find_text_style(text, style_card_figures), tile.figures, slice_x(first, 0.46f, 1.0f));
            draw_label(batch, text.font, find_text_style(text, style_card_detail), tile.subtitle, slice_y(lines, 0.5f, 1.0f));
        } else if (tile.preview) {
            const ui_rect thumbnail = slice_y(inner, 0.0f, 0.48f);
            draw_hole_thumbnail(batch, *tile.preview, thumbnail.center, thumbnail.half_size, ground);
            draw_label(batch, text.font, find_text_style(text, style_tile_label_small), tile.title, slice_y(inner, 0.50f, 0.82f));
            draw_label(batch, text.font, find_text_style(text, style_tile_hint_small), tile.subtitle, slice_y(inner, 0.82f, 1.0f));
        } else if (tile.subtitle.empty()) {
            draw_label(batch, text.font, find_text_style(text, style_tile_label), tile.title, inner);
        } else {
            draw_label(batch, text.font, find_text_style(text, style_tile_label), tile.title, slice_y(inner, 0.0f, 0.64f));
            draw_label(batch, text.font, find_text_style(text, style_tile_hint), tile.subtitle, slice_y(inner, 0.64f, 1.0f));
        }
    }

    const glm::vec2 arrow_half(0.04f, 0.04f);
    if (startup_is_picker(menu.screen)) {
        // The box the grid's tiles fit, its arrows outside its right edge
        // by the top and bottom rows.
        const glm::vec2 top_left = startup_tile_center(menu.screen, 0, tile_count) + glm::vec2(-tile_half.x, tile_half.y);
        const int tiles_shown = startup_picker_columns(menu.screen) * startup_picker_rows(menu.screen);
        const glm::vec2 bottom_right =
            startup_tile_center(menu.screen, tiles_shown - 1, tile_count) + glm::vec2(tile_half.x, -tile_half.y);
        const glm::vec2 margin(0.02f, 0.025f);
        const glm::vec2 box_center = 0.5f * (top_left + bottom_right);
        const glm::vec2 box_half = 0.5f * glm::abs(bottom_right - top_left) + margin;
        draw_button_outline(batch, box_center, box_half, glm::vec3(0.50f, 0.52f, 0.48f), 0.44f);
        const float arrow_x = box_center.x + box_half.x - arrow_half.x - 0.01f;
        if (menu.more_above) {
            draw_arrow_icon(batch, glm::vec2(arrow_x, box_center.y + box_half.y + arrow_half.y + 0.01f), glm::vec2(0.0f, 1.0f),
                            arrow_half);
        }
        if (menu.more_below) {
            draw_arrow_icon(batch, glm::vec2(arrow_x, box_center.y - box_half.y - arrow_half.y - 0.01f), glm::vec2(0.0f, -1.0f),
                            arrow_half);
        }
    } else {
        const float arrow_x = tile_half.x + 0.07f;
        if (menu.more_above) {
            const glm::vec2 at(arrow_x, startup_tile_center(menu.screen, 0, tile_count).y);
            draw_arrow_icon(batch, at, glm::vec2(0.0f, 1.0f), arrow_half);
        }
        if (menu.more_below && tile_count >= 2) {
            const glm::vec2 at(arrow_x, startup_tile_center(menu.screen, tile_count - 2, tile_count).y);
            draw_arrow_icon(batch, at, glm::vec2(0.0f, -1.0f), arrow_half);
        }
    }


}

void draw_loading_screen(overlay_batch& batch, const text_assets& text) {
    // The title on its grass, as on the main menu, in the loading line's font pixel.
    const ui_rect loading_box{glm::vec2(0.0f, -0.40f), glm::vec2(0.70f, 0.045f)};
    const text_style& style = find_text_style(text, style_subtitle);
    const int block = layout_text(text.font, style, lookup_text(text, text_menu_loading), loading_box, batch.grid).scale;
    draw_menu_ground(batch, title_logo_box, block);
    draw_menu_logo(batch, text, title_logo_box, block);
    draw_label(batch, text.font, style, lookup_text(text, text_menu_loading), loading_box);
}
