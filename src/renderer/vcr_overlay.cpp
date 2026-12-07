#include "renderer/vcr_overlay.h"

#include "game/text_ids.h"
#include "renderer/pixel_font.h"

#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace {
// The text with its edge one font pixel down and right, both inside `box`.
void draw_burned_in(overlay_batch& batch, const text_assets& text, const text_style& style, const std::string& label,
                    const ui_rect& box) {
    const text_layout sized = layout_text(text.font, style, label, box, batch.grid);
    const glm::vec2 edge(sized.cell.x, -sized.cell.y);
    const ui_rect inner = rect_from_edges(rect_left(box), rect_bottom(box) - edge.y, rect_right(box) - edge.x, rect_top(box));
    const text_layout layout = layout_text_at_scale(text.font, style, label, inner, batch.grid, sized.scale);
    draw_burned_in_layout(batch, text.font, layout, style.color, find_text_style(text, style_burn_in_shadow).color);
}
}

ui_rect vcr_tag_box() {
    return rect_from_edges(0.40f, 0.905f, 0.92f, 0.975f);
}

void draw_vcr_title(overlay_batch& batch, const text_assets& text, const render_vcr& vcr) {
    if (!vcr.title.empty()) {
        draw_burned_in(batch, text, find_text_style(text, style_tour_title), vcr.title, rect_from_edges(-0.80f, -0.20f, 0.80f, 0.20f));
    }
    if (!vcr.keys.empty()) {
        const text_style& style = with_align(find_text_style(text, style_burn_in), text_align::center);
        draw_burned_in(batch, text, style, vcr.keys, rect_from_edges(-0.36f, -0.97f, 0.60f, -0.78f));
    }
}

ui_rect prompt_box() {
    return rect_from_edges(-0.60f, -0.97f, 0.60f, -0.78f);
}

void draw_prompts(overlay_batch& batch, const text_assets& text, const std::vector<std::string>& lines) {
    std::string label;
    for (const std::string& line : lines) {
        label += label.empty() ? line : "\n" + line;
    }
    if (label.empty()) {
        return;
    }
    const text_style& style = with_align(find_text_style(text, style_burn_in), text_align::center);
    draw_burned_in(batch, text, style, label, prompt_box());
}

void draw_vcr_tag(overlay_batch& batch, const text_assets& text, const render_vcr& vcr) {
    if (vcr.tag == vcr_tag::none) {
        return;
    }
    draw_burned_in(batch, text, find_text_style(text, style_vcr_tag),
                   lookup_text(text, vcr.tag == vcr_tag::play ? text_vcr_play : text_vcr_pause), vcr_tag_box());
}
