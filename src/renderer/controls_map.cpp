#include "renderer/controls_map.h"
#include "game/text_ids.h"
#include "renderer/control_icons.h"
#include "renderer/pixel_font.h"
#include "renderer/ui_rect.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace {
enum class help_control_icon {
    wasd,
    arrows,
    mouse,
    key_f,
    swing,
    space,
    shift,
    key_z,
    tab,
    caps_lock,
    escape,
    key_1,
    key_2,
    key_v,
    key_c,
    key_q
};

void draw_key_cap(overlay_batch& batch, const text_assets& text, const char* key, const glm::vec2 center, const glm::vec2 half_size) {
    draw_key_button(batch, center, half_size);
    draw_label(batch, text.font, find_text_style(text, style_control_key), lookup_text(text, key), ui_rect{center, half_size});
}

void draw_help_control_icon(overlay_batch& batch,
                            const text_assets& text,
                            const help_control_icon icon,
                            const glm::vec2 center) {
    const glm::vec2 small_half(0.066f, 0.052f);
    const glm::vec2 wide_half(0.138f, 0.052f);
    const glm::vec2 key_half(0.052f, 0.046f);

    // WASD and the arrows as on the keyboard: one key over three.
    const glm::vec2 cluster_half(0.040f, 0.040f);
    const float column = 0.088f;
    const glm::vec2 top = center + glm::vec2(0.0f, 0.047f);
    const glm::vec2 bottom = center - glm::vec2(0.0f, 0.047f);
    const glm::vec2 side(column, 0.0f);
    const auto arrow_key = [&](const glm::vec2 at, const glm::vec2 direction) {
        draw_key_button(batch, at, cluster_half);
        draw_arrow_icon(batch, at, direction, cluster_half);
    };

    switch (icon) {
    case help_control_icon::wasd:
        draw_key_cap(batch, text, text_controls_key_w, top, cluster_half);
        draw_key_cap(batch, text, text_controls_key_a, bottom - side, cluster_half);
        draw_key_cap(batch, text, text_controls_key_s, bottom, cluster_half);
        draw_key_cap(batch, text, text_controls_key_d, bottom + side, cluster_half);
        break;
    case help_control_icon::arrows:
        arrow_key(top, glm::vec2(0.0f, 1.0f));
        arrow_key(bottom - side, glm::vec2(-1.0f, 0.0f));
        arrow_key(bottom, glm::vec2(0.0f, -1.0f));
        arrow_key(bottom + side, glm::vec2(1.0f, 0.0f));
        break;
    case help_control_icon::mouse:
        draw_key_cap(batch, text, text_controls_mouse, center, wide_half);
        break;
    case help_control_icon::key_f:
        draw_key_cap(batch, text, text_controls_key_f, center, key_half);
        break;
    case help_control_icon::swing:
        // R and X side by side about the centre.
        draw_key_cap(batch, text, text_controls_key_r, center - glm::vec2(small_half.x + 0.006f, 0.0f), cluster_half);
        draw_key_cap(batch, text, text_controls_key_x, center + glm::vec2(cluster_half.x + 0.006f, 0.0f), small_half);
        break;
    case help_control_icon::space:
        draw_key_button(batch, center, wide_half);
        draw_space_icon(batch, center, wide_half);
        break;
    case help_control_icon::shift:
        draw_key_button(batch, center, small_half);
        draw_shift_icon(batch, center, small_half);
        break;
    case help_control_icon::key_z:
        draw_key_cap(batch, text, text_controls_key_z, center, small_half);
        break;
    case help_control_icon::tab:
        draw_key_cap(batch, text, text_controls_key_tab, center, small_half);
        break;
    case help_control_icon::caps_lock:
        draw_key_cap(batch, text, text_controls_key_caps_lock, center, small_half);
        break;
    case help_control_icon::escape:
        draw_key_cap(batch, text, text_controls_key_escape, center, small_half);
        break;
    case help_control_icon::key_1:
        draw_key_cap(batch, text, text_controls_key_1, center, key_half);
        break;
    case help_control_icon::key_2:
        draw_key_cap(batch, text, text_controls_key_2, center, key_half);
        break;
    case help_control_icon::key_v:
        draw_key_cap(batch, text, text_controls_key_v, center, key_half);
        break;
    case help_control_icon::key_q:
        draw_key_cap(batch, text, text_controls_key_q, center, key_half);
        break;
    case help_control_icon::key_c:
        draw_key_cap(batch, text, text_controls_key_c, center, key_half);
        break;
    }
}

struct help_row {
    help_control_icon icon;
    glm::vec2 icon_center;
    // The label's box runs from here down to the next row's label.
    float label_top;
    const char* key;
};

// A column's labels sit between label_left and label_right.
struct help_column {
    float label_left;
    float label_right;
    std::vector<help_row> rows;
};

constexpr float help_column_bottom = -0.80f;
constexpr float help_row_gap = 0.02f;

ui_rect help_label_box(const help_column& column, const std::size_t row) {
    const float bottom = row + 1 < column.rows.size() ? column.rows[row + 1].label_top + help_row_gap : help_column_bottom;
    return rect_from_edges(column.label_left, bottom, column.label_right, column.rows[row].label_top);
}

}

void draw_controls_map(overlay_batch& batch, const text_assets& text) {
    const std::vector<help_column> columns{
        {-0.46f, 0.14f, {
            {help_control_icon::wasd, glm::vec2(-0.66f, 0.43f), 0.51f, text_help_wasd},
            {help_control_icon::arrows, glm::vec2(-0.66f, 0.12f), 0.20f, text_help_arrows},
            {help_control_icon::mouse, glm::vec2(-0.66f, -0.08f), -0.03f, text_help_mouse},
            {help_control_icon::key_f, glm::vec2(-0.66f, -0.26f), -0.21f, text_help_key_f},
            {help_control_icon::swing, glm::vec2(-0.66f, -0.45f), -0.40f, text_help_swing},
            {help_control_icon::space, glm::vec2(-0.66f, -0.59f), -0.54f, text_help_space},
            {help_control_icon::shift, glm::vec2(-0.66f, -0.73f), -0.68f, text_help_shift},
        }},
        {0.45f, 0.84f, {
            {help_control_icon::key_z, glm::vec2(0.30f, 0.46f), 0.51f, text_help_key_z},
            {help_control_icon::tab, glm::vec2(0.30f, 0.34f), 0.39f, text_help_tab},
            {help_control_icon::caps_lock, glm::vec2(0.30f, 0.22f), 0.27f, text_help_caps_lock},
            {help_control_icon::key_c, glm::vec2(0.30f, 0.10f), 0.15f, text_help_key_c},
            {help_control_icon::key_v, glm::vec2(0.30f, -0.02f), 0.03f, text_help_key_v},
            {help_control_icon::escape, glm::vec2(0.30f, -0.14f), -0.09f, text_help_escape},
            {help_control_icon::key_1, glm::vec2(0.30f, -0.28f), -0.23f, text_help_key_1},
            {help_control_icon::key_2, glm::vec2(0.30f, -0.40f), -0.35f, text_help_key_2},
            {help_control_icon::key_q, glm::vec2(0.30f, -0.54f), -0.49f, text_help_key_q},
        }},
    };

    // One shared size, set by the label with the least room.
    const text_style& style = find_text_style(text, style_body);
    int scale = 0;
    for (const help_column& column : columns) {
        for (std::size_t i = 0; i < column.rows.size(); ++i) {
            const int fits = fit_text_scale(text.font, style, lookup_text(text, column.rows[i].key), help_label_box(column, i), batch.grid);
            scale = scale == 0 ? fits : std::min(scale, fits);
        }
    }
    scale = std::max(scale, style.min_scale);

    for (const help_column& column : columns) {
        for (std::size_t i = 0; i < column.rows.size(); ++i) {
            const help_row& row = column.rows[i];
            draw_help_control_icon(batch, text, row.icon, row.icon_center);
            draw_text_layout(batch,
                             text.font,
                             layout_text_at_scale(text.font, style, lookup_text(text, row.key), help_label_box(column, i), batch.grid, scale),
                             style.color);
        }
    }
}

