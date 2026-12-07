#include "renderer/osd_overlay.h"

#include "game/text_ids.h"
#include "renderer/hud_overlay.h"
#include "renderer/hud_panel.h"
#include "renderer/pixel_font.h"
#include "renderer/ui_rect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

namespace {
const glm::vec3 osd_white(0.97f, 0.97f, 0.94f);
const glm::vec3 osd_black(0.0f);
// A target when the batch has none: the picture's usual size.
constexpr overlay_grid fallback_grid{320, 240};
// A segment reaching further off screen than this (clip units) is not drawn.
constexpr float far_off_screen = 4.0f;

overlay_grid grid_of(const overlay_batch& batch) {
    return batch.grid.width > 0 && batch.grid.height > 0 ? batch.grid : fallback_grid;
}

glm::ivec2 to_pixel(const overlay_grid grid, const glm::vec2 clip) {
    return glm::ivec2(static_cast<int>(std::floor((clip.x + 1.0f) * 0.5f * static_cast<float>(grid.width))),
                      static_cast<int>(std::floor((clip.y + 1.0f) * 0.5f * static_cast<float>(grid.height))));
}

// Every target pixel of the stepped line from `a` to `b` (Bresenham).
std::vector<glm::ivec2> line_pixels(const glm::ivec2 a, const glm::ivec2 b) {
    std::vector<glm::ivec2> pixels;
    const int dx = std::abs(b.x - a.x);
    const int dy = -std::abs(b.y - a.y);
    const int sx = a.x < b.x ? 1 : -1;
    const int sy = a.y < b.y ? 1 : -1;
    int error = dx + dy;
    glm::ivec2 at = a;
    while (true) {
        pixels.push_back(at);
        if (at == b) {
            break;
        }
        const int twice = 2 * error;
        if (twice >= dy) {
            error += dy;
            at.x += sx;
        }
        if (twice <= dx) {
            error += dx;
            at.y += sy;
        }
    }
    return pixels;
}

// Edge first, then the line over it, so the edge never covers the line;
// each pixel at its `alphas` (all opaque when none).
void draw_pixels(overlay_batch& batch, const std::vector<glm::ivec2>& pixels, const std::vector<float>& alphas = {}) {
    const overlay_grid grid = grid_of(batch);
    const glm::vec2 pixel(2.0f / static_cast<float>(grid.width), 2.0f / static_cast<float>(grid.height));
    const auto centre = [&](const glm::ivec2 at) {
        return glm::vec2((static_cast<float>(at.x) + 0.5f) * pixel.x - 1.0f, (static_cast<float>(at.y) + 0.5f) * pixel.y - 1.0f);
    };
    const auto on_target = [&](const glm::ivec2 at) {
        return at.x >= -1 && at.y >= -1 && at.x <= grid.width && at.y <= grid.height;
    };
    const auto alpha = [&](const std::size_t i) { return i < alphas.size() ? alphas[i] : 1.0f; };
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (on_target(pixels[i]) && alpha(i) > 0.0f) {
            draw_overlay_quad(batch, centre(pixels[i]), pixel * 1.5f, osd_black, alpha(i));
        }
    }
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        if (on_target(pixels[i]) && alpha(i) > 0.0f) {
            draw_overlay_quad(batch, centre(pixels[i]), pixel * 0.5f, osd_white, alpha(i));
        }
    }
}


}

void draw_osd_line(overlay_batch& batch, const glm::vec2 a, const glm::vec2 b) {
    if (glm::any(glm::greaterThan(glm::abs(a), glm::vec2(far_off_screen))) ||
        glm::any(glm::greaterThan(glm::abs(b), glm::vec2(far_off_screen)))) {
        return;
    }
    const overlay_grid grid = grid_of(batch);
    draw_pixels(batch, line_pixels(to_pixel(grid, a), to_pixel(grid, b)));
}

void draw_world_segments(overlay_batch& batch, const std::vector<std::pair<glm::vec3, glm::vec3>>& segments,
                         const glm::mat4& view_proj) {
    for (const auto& [from, to] : segments) {
        const std::optional<glm::vec2> a = project_to_screen(view_proj, from);
        const std::optional<glm::vec2> b = project_to_screen(view_proj, to);
        if (a && b) {
            draw_osd_line(batch, *a, *b);
        }
    }
}

void draw_green_read(overlay_batch& batch, const std::vector<render_read_dot>& dots, const glm::mat4& view_proj) {
    std::vector<glm::ivec2> pixels;
    std::vector<float> alphas;
    const overlay_grid grid = grid_of(batch);
    for (const render_read_dot& dot : dots) {
        const std::optional<glm::vec2> projected = project_to_screen(view_proj, dot.position);
        if (projected && glm::all(glm::lessThanEqual(glm::abs(*projected), glm::vec2(far_off_screen)))) {
            pixels.push_back(to_pixel(grid, *projected));
            alphas.push_back(dot.alpha);
        }
    }
    draw_pixels(batch, pixels, alphas);
}

void draw_putt_meter(overlay_batch& batch, const render_data& data, const glm::mat4& view_proj) {
    if (!data.putt_meter || data.putt_meter->track.size() < 2) { return; }
    constexpr float unlit = 0.3f;
    const std::vector<glm::vec3>& track = data.putt_meter->track;
    const float last = static_cast<float>(track.size() - 1);
    std::vector<glm::ivec2> pixels;
    std::vector<float> alphas;
    const overlay_grid grid = grid_of(batch);
    for (std::size_t i = 1; i < track.size(); ++i) {
        const std::optional<glm::vec2> a = project_to_screen(view_proj, track[i - 1]);
        const std::optional<glm::vec2> b = project_to_screen(view_proj, track[i]);
        if (!a || !b || glm::any(glm::greaterThan(glm::abs(*a), glm::vec2(far_off_screen))) ||
            glm::any(glm::greaterThan(glm::abs(*b), glm::vec2(far_off_screen)))) {
            continue;
        }
        const std::vector<glm::ivec2> step = line_pixels(to_pixel(grid, *a), to_pixel(grid, *b));
        for (std::size_t k = 0; k < step.size(); ++k) {
            const float along = (static_cast<float>(i - 1) + static_cast<float>(k) / static_cast<float>(step.size())) / last;
            pixels.push_back(step[k]);
            alphas.push_back(along <= data.putt_meter->dialled ? 1.0f : unlit);
        }
    }
    draw_pixels(batch, pixels, alphas);
}

void draw_shot_preview(overlay_batch& batch, const render_data& data, const glm::mat4& view_proj) {
    std::vector<glm::ivec2> pixels;
    std::vector<float> alphas;
    const overlay_grid grid = grid_of(batch);
    const std::vector<glm::vec3>& line = data.osd_line;
    const float last = static_cast<float>(std::max<std::size_t>(1, line.size() - 1));
    std::optional<glm::vec2> previous;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const std::optional<glm::vec2> projected = project_to_screen(view_proj, line[i]);
        if (projected && previous && glm::all(glm::lessThanEqual(glm::abs(*projected), glm::vec2(far_off_screen))) &&
            glm::all(glm::lessThanEqual(glm::abs(*previous), glm::vec2(far_off_screen)))) {
            const std::vector<glm::ivec2> step = line_pixels(to_pixel(grid, *previous), to_pixel(grid, *projected));
            // Fading out along the way: where it starts, not where it ends.
            for (std::size_t k = 0; k < step.size(); ++k) {
                const float along = (static_cast<float>(i - 1) + static_cast<float>(k) / static_cast<float>(step.size())) / last;
                pixels.push_back(step[k]);
                alphas.push_back(1.0f - along);
            }
        }
        previous = projected;
    }
    draw_pixels(batch, pixels, alphas);
}
