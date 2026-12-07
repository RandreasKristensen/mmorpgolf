#include "renderer/menu_panel.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include <glm/glm.hpp>

#include "renderer/overlay_shading.h"

namespace {
const glm::vec3 soil_dark(0.12f, 0.075f, 0.045f);
const glm::vec3 soil_lit(0.44f, 0.30f, 0.18f);
const glm::vec3 wood_lit(0.90f, 0.76f, 0.52f);
const glm::vec3 wood_dark(0.58f, 0.42f, 0.25f);
// How far past the words the divot reaches, and how wide its turf lip is (target pixels).
constexpr float panel_margin = 10.0f;
constexpr float lip_pixels = 3.0f;

struct pixel_box {
    glm::vec2 center;
    glm::vec2 half;
};

pixel_box pixels_of(const ui_rect& rect, const overlay_grid& grid) {
    const glm::vec2 size(static_cast<float>(grid.width), static_cast<float>(grid.height));
    return pixel_box{glm::vec2((rect.center.x + 1.0f) * 0.5f, (1.0f - rect.center.y) * 0.5f) * size,
                     rect.half_size * 0.5f * size + glm::vec2(panel_margin)};
}

// The turf lip round the divot: its outer face lit toward the light, shaded away.
std::optional<glm::vec3> lip(const glm::vec2 outward, const float beyond, const float lip_share) {
    if (beyond > lip_share) { return std::nullopt; }
    return banded(0.5f + 0.5f * slope_light(glm::normalize(outward)), 3, menu_palette::grass * 0.75f,
                  glm::min(menu_palette::grass * 1.30f, glm::vec3(1.0f)));
}

// Pixel scatter, the same every frame.
bool speck(const glm::ivec2 pixel) {
    const unsigned hash = (static_cast<unsigned>(pixel.x) * 73856093U) ^ (static_cast<unsigned>(pixel.y) * 19349663U);
    return (hash >> 4U) % 37U == 0U;
}
}  // namespace

void draw_menu_divot(overlay_batch& batch, const ui_rect& words, const int block) {
    const pixel_box box = pixels_of(words, batch.grid);
    const float lip_reach = std::max(lip_pixels, static_cast<float>(block));
    const glm::vec2 reach = box.half + glm::vec2(lip_reach + static_cast<float>(block));
    const glm::ivec2 min(glm::floor(box.center - reach));
    const glm::ivec2 max(glm::ceil(box.center + reach));
    const float lip_share = lip_reach / box.half.y;
    draw_pixel_runs(batch, min, max, block, [&](const glm::ivec2 pixel) -> std::optional<glm::vec3> {
        const glm::vec2 inside = (glm::vec2(pixel) + 0.5f - box.center) / box.half;
        const float angle = std::atan2(inside.y, inside.x);
        const float edge = 1.0f + 0.05f * std::sin(3.0f * angle + 1.0f) + 0.035f * std::sin(5.0f * angle + 2.0f);
        const float out = glm::length(inside) / edge;
        if (out >= 1.0f) { return lip(inside, out - 1.0f, lip_share); }
        // The walls face the hollow's middle: lit on the far side from the light.
        const float wall = std::clamp((out - 0.62f) / 0.38f, 0.0f, 1.0f);
        const float light = 0.42f + wall * 0.45f * slope_light(-glm::normalize(inside)) + (speck(pixel) ? 0.18f : 0.0f);
        return banded(light, 5, soil_dark, soil_lit);
    });
}

void draw_tee_marker(overlay_batch& batch, const float right, const float middle, const int block) {
    const overlay_grid& grid = batch.grid;
    const float radius = static_cast<float>(3 * std::max(1, block));
    const float peg = static_cast<float>(4 * std::max(1, block));
    const glm::vec2 anchor((right + 1.0f) * 0.5f * static_cast<float>(grid.width), (1.0f - middle) * 0.5f * static_cast<float>(grid.height));
    const glm::vec2 ball(anchor.x - radius, anchor.y - 0.5f * (2.0f * radius + peg) + radius);
    const float cup_top = ball.y + radius * 0.6f;
    const float bottom = ball.y + radius + peg;
    const glm::ivec2 min(glm::floor(glm::vec2(ball.x - radius - 1.0f, ball.y - radius - 1.0f)));
    const glm::ivec2 max(glm::ceil(glm::vec2(ball.x + radius + 1.0f, bottom)));
    draw_pixel_runs(batch, min, max, block, [&](const glm::ivec2 pixel) -> std::optional<glm::vec3> {
        const glm::vec2 at = glm::vec2(pixel) + 0.5f;
        const glm::vec2 offset = (at - ball) / radius;
        if (glm::dot(offset, offset) <= 1.0f) {
            return banded(sphere_light(offset), 4, menu_palette::ball_shade, menu_palette::ball_lit);
        }
        if (at.y < cup_top) { return std::nullopt; }
        // The tee tapers from its cup under the ball to a point, lit on the left.
        const float down = (at.y - cup_top) / (bottom - cup_top);
        const float half = std::max(0.5f, radius * 0.6f * (1.0f - down));
        const float across = (at.x - ball.x) / half;
        if (std::abs(across) > 1.0f) { return std::nullopt; }
        return across < 0.3f ? wood_lit : wood_dark;
    });
}
