#include "renderer/hud_overlay.h"

#include "renderer/online_overlay.h"
#include "renderer/osd_overlay.h"

#include "game/text_ids.h"
#include "renderer/book_overlay.h"
#include "renderer/control_icons.h"
#include "renderer/pixel_icon_draw.h"
#include "renderer/effect_shelf_layout.h"
#include "renderer/effect_shelf_overlay.h"
#include "renderer/vignette_overlay.h"
#include "renderer/hud_boxes.h"
#include "renderer/hud_panel.h"
#include "renderer/pixel_font.h"
#include "renderer/rangefinder_overlay.h"
#include "renderer/scorecard_overlay.h"
#include "renderer/shot_number_overlay.h"
#include "renderer/swing_dial.h"
#include "renderer/ui_rect.h"
#include "renderer/vcr_overlay.h"
#include "renderer/xp_drop_layout.h"

#include <algorithm>
#include <cstdint>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

namespace {
// An XP drop's icon, in UI grid pixels across.
constexpr float xp_icon_pixels = 14.0f;

void draw_fps_counter(overlay_batch& batch, const text_assets& text, const std::string& label) {
    draw_label(batch, text.font, find_text_style(text, style_debug_fps), label, rect_from_edges(-0.97f, 0.86f, 0.30f, 0.98f));
}

// Developer diagnostics: the lines come from profiling, not the string table.
void draw_profile_overlay(overlay_batch& batch, const text_assets& text, const frame_profile& profile, const std::uint64_t sync_breaches) {
    std::string lines;
    for (const std::string& line : format_profile_overlay_lines(profile)) {
        lines += lines.empty() ? line : "\n" + line;
    }
    lines += "\nSync breaches " + std::to_string(sync_breaches);
    draw_label(batch, text.font, find_text_style(text, style_debug_profile), lines, rect_from_edges(-0.97f, -0.95f, 0.95f, 0.85f));
}

void draw_xp_drops(overlay_batch& batch, const text_assets& text, const std::vector<render_xp_drop>& drops) {
    const text_style& label_style = find_text_style(text, style_xp_drop);
    for (const xp_drop_slot& slot : layout_xp_drops(drops, batch.grid)) {
        const render_xp_drop& drop = drops[slot.drop];
        const ui_rect& box = slot.box;
        if (batch.grid.width > 0 && batch.grid.height > 0) {
            const glm::vec2 icon_half = effect_pixels(batch.grid, xp_icon_pixels) * 0.5f;
            draw_pixel_icon(batch, drop.icon, ui_rect{glm::vec2(rect_left(box) + 0.05f, box.center.y), icon_half}, slot.alpha);
        }

        // No panel: a dark copy a hair below and right keeps the text readable on the picture.
        const std::string label = format_text(text, text_hud_xp_drop, {{"xp", std::to_string(drop.xp)}});
        const ui_rect text_box = rect_from_edges(rect_left(box) + 0.10f, rect_bottom(box) + 0.004f, rect_right(box), rect_top(box) - 0.004f);
        const glm::vec2 shadow = glm::vec2(0.008f, -0.014f);
        const text_layout shadow_layout = layout_text(text.font, label_style, label, ui_rect{text_box.center + shadow, text_box.half_size}, batch.grid);
        draw_text_layout(batch, text.font, shadow_layout, glm::vec3(0.04f, 0.035f, 0.03f), slot.alpha);
        draw_text_layout(batch, text.font, layout_text(text.font, label_style, label, text_box, batch.grid), label_style.color, slot.alpha);
    }
}

}

std::optional<glm::vec2> project_to_screen(const glm::mat4& view_proj, const glm::vec3& world_position) {
    const glm::vec4 clip = view_proj * glm::vec4(world_position, 1.0f);
    if (clip.w <= 0.0f) {
        return std::nullopt;
    }
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    if (ndc.z < -1.0f || ndc.z > 1.0f) {
        return std::nullopt;
    }
    return glm::vec2(ndc.x, ndc.y);
}

void draw_hud(overlay_batch& batch, const text_assets& text, const render_data& data, const glm::mat4& view_proj) {
    for (const vignette_look& look : data.vignettes) {
        draw_vignette(batch, look.colour, look.strength);
    }
    draw_name_tags(batch, text, data.name_tags, view_proj,
                   data.show_rangefinder ? std::optional<float>(data.rangefinder_eyepiece.magnification) : std::nullopt);
    if (data.show_scorecard) {
        draw_compact_scorecard(batch, text, data.scorecard);
    }
    if (data.show_rangefinder) {
        draw_rangefinder(batch, text, data, view_proj);
    }
    if (data.bag_highlight) {
        if (const auto point = project_to_screen(view_proj, data.bag_highlight->first)) {
            const glm::vec2 pixel = effect_pixels(batch.grid, 1.0f);
            const ui_rect box{*point + glm::vec2(0.0f, pixel.y * 28.0f), pixel * glm::vec2(24.0f, 10.0f)};
            const auto style = with_align(find_text_style(text, style_club_in_hand), text_align::center);
            draw_burned_in_layout(batch, text.font, layout_text(text.font, style, data.bag_highlight->second, box, batch.grid),
                style.color, find_text_style(text, style_burn_in_shadow).color);
        }
    }
    draw_carried_clubs(batch, text, data.carried_clubs);
    draw_effect_shelf(batch, text, data.effect_squares, data.effect_cursor, data.carried_clubs.size());
    draw_xp_drops(batch, text, data.xp_drops);
    if (data.shot_number) {
        draw_shot_number(batch, text, *data.shot_number, view_proj);
    }
    if (data.pace_number) {
        draw_shot_number(batch, text, *data.pace_number, view_proj);
    }
    for (const render_shot_number& word : data.world_words) { draw_shot_number(batch, text, word, view_proj); }
    draw_green_read(batch, data.green_read_dots, view_proj);
    draw_world_segments(batch, data.solid_outlines, view_proj);
    draw_shot_preview(batch, data, view_proj);
    draw_putt_meter(batch, data, view_proj);
    if (data.swing_dial) {
        draw_swing_dial(batch, text, *data.swing_dial, text.swing_dial);
    }
    draw_prompts(batch, text, data.prompts);
    draw_notice(batch, text, data.notice_label, data.notice_severity);
    draw_effect_tooltip(batch, text, data.effect_squares, data.effect_cursor, data.carried_clubs.size(),
                        data.mouse_cursor ? std::optional<ui_rect>(mouse_cursor_box(*data.mouse_cursor, batch.grid)) : std::nullopt);
    if (data.book) {
        draw_book(batch, text, *data.book);
    }
}

void draw_debug_text(overlay_batch& batch, const text_assets& text, const render_data& data) {
    draw_fps_counter(batch, text, data.fps_label);
    if (data.profile_summary) { draw_profile_overlay(batch, text, *data.profile_summary, data.sync_breaches); }
}
