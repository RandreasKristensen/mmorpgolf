#include "renderer/overlay_shading.h"

#include <algorithm>
#include <cmath>

#include <glm/glm.hpp>

glm::vec3 menu_light() { return glm::normalize(glm::vec3(-0.45f, 0.55f, 0.70f)); }

glm::vec2 menu_light_on_screen() { return glm::normalize(glm::vec2(-0.45f, -0.55f)); }

void draw_pixel_runs(overlay_batch& batch, const glm::ivec2 min, const glm::ivec2 max, const int block,
                     const pixel_shader& shade) {
    const overlay_grid& grid = batch.grid;
    if (grid.width <= 0 || grid.height <= 0) { return; }
    const int size = std::max(1, block);
    const glm::ivec2 limit(grid.width, grid.height);
    const glm::ivec2 from = glm::max(min, glm::ivec2(0)) / size * size;
    const glm::ivec2 to = glm::min(max, limit);
    const glm::vec2 clip_per_pixel(2.0f / static_cast<float>(grid.width), 2.0f / static_cast<float>(grid.height));
    const auto run = [&](const int y, const int start, const int end, const glm::vec3 color) {
        const glm::vec2 a(static_cast<float>(start) * clip_per_pixel.x - 1.0f, 1.0f - static_cast<float>(y) * clip_per_pixel.y);
        const glm::vec2 b(static_cast<float>(std::min(end, limit.x)) * clip_per_pixel.x - 1.0f,
                          1.0f - static_cast<float>(std::min(y + size, limit.y)) * clip_per_pixel.y);
        draw_overlay_quad(batch, 0.5f * (a + b), 0.5f * glm::abs(b - a), color, 1.0f);
    };
    for (int y = from.y; y < to.y; y += size) {
        int start = from.x;
        std::optional<glm::vec3> current;
        for (int x = from.x; x < to.x + size; x += size) {
            const std::optional<glm::vec3> color = x < to.x ? shade(glm::ivec2(x + size / 2, y + size / 2)) : std::nullopt;
            if (color == current) { continue; }
            if (current) { run(y, start, x, *current); }
            current = color;
            start = x;
        }
    }
}

glm::vec3 banded(const float amount, const int bands, const glm::vec3 dark, const glm::vec3 lit) {
    const int level = std::clamp(static_cast<int>(std::floor(amount * static_cast<float>(bands))), 0, bands - 1);
    return glm::mix(dark, lit, static_cast<float>(level) / static_cast<float>(std::max(1, bands - 1)));
}

float sphere_light(const glm::vec2 offset) {
    const float across = glm::dot(offset, offset);
    if (across > 1.0f) { return 0.0f; }
    const glm::vec3 normal(offset.x, -offset.y, std::sqrt(1.0f - across));
    const glm::vec3 light = menu_light();
    const float diffuse = std::max(0.0f, glm::dot(normal, light));
    const float highlight = std::pow(std::max(0.0f, glm::dot(normal, glm::normalize(light + glm::vec3(0.0f, 0.0f, 1.0f)))), 30.0f);
    return std::clamp(0.15f + 0.80f * diffuse + 0.35f * highlight, 0.0f, 1.0f);
}

float slope_light(const glm::vec2 facing) { return glm::dot(facing, menu_light_on_screen()); }
