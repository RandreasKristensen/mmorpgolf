#include "renderer/controls_map.h"
#include "game/text_ids.h"
#include "renderer/pixel_font.h"
#include "renderer/ui_rect.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <sstream>
#include <string>
#include <vector>

namespace {
enum class section { on_foot, cart, ball, menus };

const char* section_heading(const section of) {
    switch (of) {
    case section::on_foot: return text_controls_section_on_foot;
    case section::cart: return text_controls_section_cart;
    case section::ball: return text_controls_section_ball;
    case section::menus: return text_controls_section_menus;
    }
    return text_controls_section_on_foot;
}

const char* section_text(const controls_scheme scheme, const section of) {
    constexpr std::array<std::array<const char*, 4>, controls_scheme_count> keys{{
        {text_controls_mouse_on_foot, text_controls_mouse_cart, text_controls_mouse_ball, text_controls_mouse_menus},
        {text_controls_touchpad_on_foot, text_controls_touchpad_cart, text_controls_touchpad_ball, text_controls_touchpad_menus},
        {text_controls_controller_on_foot, text_controls_controller_cart, text_controls_controller_ball,
         text_controls_controller_menus},
    }};
    return keys[static_cast<std::size_t>(scheme)][static_cast<std::size_t>(of)];
}

enum class row_kind { heading, subheading, control };

struct row {
    row_kind kind = row_kind::control;
    std::string keys;    // a heading's or subheading's text
    std::string action;  // a control's
};

// A section's rows: its heading, then a row per line of its text.
std::vector<row> section_rows(const text_assets& text, const controls_scheme scheme, const section of) {
    std::vector<row> rows{row{row_kind::heading, lookup_text(text, section_heading(of)), ""}};
    std::istringstream lines(lookup_text(text, section_text(scheme, of)));
    for (std::string line; std::getline(lines, line);) {
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            rows.push_back(row{row_kind::subheading, line, ""});
        } else {
            rows.push_back(row{row_kind::control, line.substr(0, tab), line.substr(tab + 1)});
        }
    }
    return rows;
}

struct column {
    float left = 0.0f;
    float right = 0.0f;
    std::vector<row> rows;  // its sections', a blank row between them
};

constexpr float map_top = 0.50f;
constexpr float map_bottom = -0.88f;
constexpr float keys_share = 0.34f;  // of a column's width, the keys' cell

text_style left_aligned(text_style style) {
    style.align = text_align::left;
    style.valign = text_valign::center;
    return style;
}

struct cell {
    const text_style* style = nullptr;
    const std::string* text = nullptr;
    ui_rect box;
};
}

const char* controls_tab_text(const controls_scheme scheme) {
    switch (scheme) {
    case controls_scheme::mouse: return text_controls_tab_mouse;
    case controls_scheme::touchpad: return text_controls_tab_touchpad;
    case controls_scheme::controller: return text_controls_tab_controller;
    }
    return text_controls_tab_mouse;
}

void draw_controls_map(overlay_batch& batch, const text_assets& text, const controls_scheme scheme) {
    std::array<column, 2> columns{column{-0.88f, -0.04f, {}}, column{0.04f, 0.88f, {}}};
    const std::array<std::array<section, 2>, 2> placed{{{section::on_foot, section::cart}, {section::ball, section::menus}}};
    std::size_t most_rows = 0;
    for (std::size_t c = 0; c < columns.size(); ++c) {
        for (const section of : placed[c]) {
            if (!columns[c].rows.empty()) { columns[c].rows.push_back(row{row_kind::subheading, "", ""}); }
            const std::vector<row> rows = section_rows(text, scheme, of);
            columns[c].rows.insert(columns[c].rows.end(), rows.begin(), rows.end());
        }
        most_rows = std::max(most_rows, columns[c].rows.size());
    }
    const float row_height = (map_top - map_bottom) / static_cast<float>(std::max<std::size_t>(1, most_rows));

    const text_style heading = left_aligned(find_text_style(text, style_heading));
    const text_style subheading = left_aligned(find_text_style(text, style_menu_tab));
    const text_style keys = left_aligned(find_text_style(text, style_control_key));
    const text_style action = left_aligned(find_text_style(text, style_body));
    std::vector<cell> cells;
    for (const column& each : columns) {
        const float split = each.left + (each.right - each.left) * keys_share;
        for (std::size_t i = 0; i < each.rows.size(); ++i) {
            const row& at = each.rows[i];
            const float top = map_top - row_height * static_cast<float>(i);
            const float bottom = top - row_height;
            if (at.keys.empty() && at.action.empty()) { continue; }
            if (at.kind == row_kind::control) {
                cells.push_back(cell{&keys, &at.keys, rect_from_edges(each.left, bottom, split, top)});
                cells.push_back(cell{&action, &at.action, rect_from_edges(split, bottom, each.right, top)});
            } else {
                cells.push_back(cell{at.kind == row_kind::heading ? &heading : &subheading, &at.keys,
                                     rect_from_edges(each.left, bottom, each.right, top)});
            }
        }
    }

    // One shared size, set by the cell with the least room.
    int scale = 0;
    for (const cell& each : cells) {
        const int fits = fit_text_scale(text.font, *each.style, *each.text, each.box, batch.grid);
        scale = scale == 0 ? fits : std::min(scale, fits);
    }
    scale = std::max(scale, action.min_scale);
    for (const cell& each : cells) {
        draw_text_layout(batch, text.font, layout_text_at_scale(text.font, *each.style, *each.text, each.box, batch.grid, scale),
                         each.style->color);
    }
}
