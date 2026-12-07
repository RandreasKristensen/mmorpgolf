#include "renderer/swing_dial.h"

#include "game/text_ids.h"
#include "renderer/pixel_font.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include <glm/gtc/constants.hpp>

namespace {
// Half-hour ticks from 6 to 12, a tick's half-width as a share of the half clock.
constexpr int half_hours = 12;
constexpr float tick_half_share = 0.004f;
constexpr float notch_half_share = 0.006f;
// The club head's length along the track, as a share of the half clock.
constexpr float head_share = 0.06f;

struct half_clock {
    glm::vec2 pivot;
    float radius;   // clip y
    float x_per_y;  // clip x per clip y for the same number of pixels
    float upper_radius_share;

    // Mirror the clock towards the right; taper every part by the same
    // angle so the hand still meets the track on the fuller lower half.
    glm::vec2 point(const float fraction, const float radius_share) const {
        const float angle = -glm::half_pi<float>() + glm::pi<float>() * fraction;
        const float y = std::sin(angle);
        const float taper = 1.0f - (1.0f - upper_radius_share) * (y + 1.0f) * 0.5f;
        return pivot + glm::vec2(std::cos(angle) * x_per_y, y) * (radius * taper * radius_share);
    }
};

float x_per_y_of(const overlay_grid grid) {
    return grid.width > 0 ? static_cast<float>(grid.height) / static_cast<float>(grid.width) : 1.0f;
}

half_clock clock_of(const swing_dial_style& style, const overlay_grid grid) {
    const float x_per_y = x_per_y_of(grid);
    return half_clock{glm::vec2(1.0f - style.right_margin - style.radius * x_per_y,
                                -1.0f + style.bottom_margin + style.radius),
                      style.radius, x_per_y, style.upper_radius_share};
}

// A ring between two radius shares from fraction `from` to `to` (an inner
// share of 0 is a pie wedge).
void draw_ring(overlay_batch& batch, const half_clock& clock, const float inner, const float outer, const float from,
               const float to, const glm::vec3 color, const float alpha) {
    constexpr float half_segments = 48.0f;
    const int segments = std::max(1, static_cast<int>(std::ceil((to - from) * half_segments)));
    for (int i = 0; i < segments; ++i) {
        const float a = from + (to - from) * static_cast<float>(i) / static_cast<float>(segments);
        const float b = from + (to - from) * static_cast<float>(i + 1) / static_cast<float>(segments);
        draw_overlay_corner_quad(batch, clock.point(a, inner), clock.point(a, outer), clock.point(b, outer), clock.point(b, inner),
                                 color, alpha);
    }
}

glm::vec3 hand_color(const swing_dial_style& style, const swing_hand hand) {
    switch (hand) {
    case swing_hand::setting:
        return style.hand_setting;
    case swing_hand::on_time:
        return style.hand_on_time;
    case swing_hand::late:
        return style.hand_late;
    case swing_hand::early:
        return style.hand_early;
    }
    return style.hand_setting;
}
}

ui_rect swing_dial_box(const swing_dial_style& style, const overlay_grid grid) {
    const half_clock clock = clock_of(style, grid);
    return rect_from_edges(clock.pivot.x - clock.radius * clock.x_per_y, clock.pivot.y - clock.radius,
                           clock.pivot.x + clock.radius * clock.x_per_y,
                           clock.pivot.y + clock.radius * clock.upper_radius_share);
}

void draw_swing_dial(overlay_batch& batch, const text_assets& text, const render_swing_dial& dial,
                     const swing_dial_style& style) {
    const half_clock clock = clock_of(style, batch.grid);
    const half_clock shadow{clock.pivot + glm::vec2(0.012f, -0.014f), clock.radius, clock.x_per_y,
                            clock.upper_radius_share};
    const float most = std::max(1.0f, dial.backswing_max);
    const float backswing = std::clamp(dial.backswing, 0.0f, most);
    const float line = 0.008f;

    // The face: a half disc with its rim and its straight edge through the pivot.
    draw_ring(batch, shadow, 0.0f, 1.0f, 0.0f, 1.0f, glm::vec3(0.0f), 0.22f);
    draw_ring(batch, clock, 0.0f, 1.0f, 0.0f, 1.0f, style.face, style.face_alpha);
    draw_ring(batch, clock, 1.0f - line / clock.radius, 1.0f, 0.0f, 1.0f, style.rim, 0.54f);
    draw_overlay_segment(batch, clock.point(0.0f, 1.0f), clock.point(1.0f, 1.0f), line * clock.x_per_y, style.rim, 0.54f);

    // Hour marks, longest at 6, 9 and 12, half-hour ticks between.
    for (int i = 0; i <= half_hours; ++i) {
        const float fraction = static_cast<float>(i) / static_cast<float>(half_hours);
        const float inner = i % 6 == 0 ? 0.80f : i % 2 == 0 ? 0.85f : 0.90f;
        draw_ring(batch, clock, inner, 0.96f, fraction - tick_half_share, fraction + tick_half_share, style.ticks, 0.85f);
    }

    // The track, the overswing past 12, the on-time window round the dialled
    // top, the backswing filled up to it and its notch.
    draw_ring(batch, clock, 0.62f, 0.74f, 0.0f, 1.0f, style.track, 0.92f);
    if (most > 1.0f) {
        draw_ring(batch, clock, 0.62f, 0.74f, 1.0f, most, style.overswing, 0.55f);
    }
    draw_ring(batch, clock, 0.58f, 0.78f, std::max(0.0f, backswing - dial.window), std::min(most, backswing + dial.window),
              style.window, 0.45f);
    if (backswing > 0.0f) {
        draw_ring(batch, clock, 0.65f, 0.71f, 0.0f, std::min(backswing, 1.0f), style.backswing, 0.92f);
    }
    if (backswing > 1.0f) {
        draw_ring(batch, clock, 0.65f, 0.71f, 1.0f, backswing, style.overswing, 0.95f);
    }
    draw_ring(batch, clock, 0.56f, 0.80f, backswing - notch_half_share, backswing + notch_half_share, style.ticks, 0.95f);

    const text_style& hours = find_text_style(text, style_hud_scale);
    const glm::vec2 hour_half(0.05f * clock.x_per_y, 0.034f);
    const std::array<std::pair<float, const char*>, 3> numbered{
        {{0.0f, text_hud_swing_six}, {0.5f, text_hud_swing_nine}, {1.0f, text_hud_swing_twelve}}};
    for (const auto& [fraction, key] : numbered) {
        draw_label(batch, text.font, hours, lookup_text(text, key), ui_rect{clock.point(fraction, 0.40f), hour_half});
    }

    // The club: its shaft from the pivot, its head on the track, trailing
    // towards 6 (or leading, at address, so it stays on the dial).
    const float hand = std::clamp(dial.meter.value_or(backswing), 0.0f, most);
    const glm::vec3 color = hand_color(style, dial.hand);
    const float head_from = std::max(0.0f, hand - head_share);
    draw_overlay_segment(batch, clock.pivot, clock.point(hand, 0.74f), 0.010f, color, 0.96f);
    draw_ring(batch, clock, 0.61f, 0.75f, head_from, head_from + head_share, color, 0.96f);
}
