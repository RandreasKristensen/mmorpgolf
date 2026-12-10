// Exports the picture on the icon's TV: the title's golf-ball O sunk in the
// menu's grass under a starry night sky, using the menu's own ball, shading and
// grass. Drawn on a 64 pixel grid for the large sizes and 32 for the small ones.
// No window or GL required.
#include "game/content_files.h"
#include "game/text_assets.h"
#include "game/text_ids.h"
#include "renderer/bmp_image.h"
#include "renderer/menu_logo.h"
#include "renderer/overlay_raster.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

const glm::vec3 sky_top(0.047f, 0.055f, 0.118f);
const glm::vec3 sky_low(0.102f, 0.125f, 0.22f);
constexpr float star_levels[] = {0.27f, 0.43f, 0.59f, 0.78f};

std::uint32_t next_random(std::uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}

// Darkening toward the top, with single-pixel stars over its upper three quarters.
void draw_night_sky(overlay_batch& batch) {
    const int size = batch.grid.height;
    const float pixel = 2.0f / static_cast<float>(size);
    for (int row = 0; row < size; ++row) {
        const float down = static_cast<float>(row) / static_cast<float>(size - 1);
        draw_overlay_quad(batch, glm::vec2(0.0f, 1.0f - (static_cast<float>(row) + 0.5f) * pixel),
                          glm::vec2(1.0f, 0.5f * pixel), glm::mix(sky_top, sky_low, down));
    }
    std::uint32_t state = 7;
    const int stars = size * size / 90;
    for (int star = 0; star < stars; ++star) {
        const int x = static_cast<int>(next_random(state) % static_cast<std::uint32_t>(size));
        const int y = static_cast<int>(next_random(state) % static_cast<std::uint32_t>(size * 3 / 4));
        const float level = star_levels[next_random(state) % 4];
        draw_overlay_quad(batch, glm::vec2(-1.0f + (static_cast<float>(x) + 0.5f) * pixel,
                                           1.0f - (static_cast<float>(y) + 0.5f) * pixel),
                          glm::vec2(0.5f * pixel), glm::vec3(level, level, glm::min(1.0f, level + 0.06f)));
    }
}

}  // namespace

int main(const int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: mmorpgolf-icon <output directory>\n");
        return 1;
    }
    const auto loaded = load_text_assets(MMORPGOLF_ASSETS_DIR);
    if (!loaded) { return 1; }
    text_assets text = *loaded;
    text.strings.entries[text_menu_logo_name] = "O";
    const std::filesystem::path output(argv[1]);
    const ui_rect hill = rect_from_edges(-0.98f, -0.62f, 0.98f, 0.62f);
    for (const int size : {64, 32}) {
        overlay_batch batch;
        batch.grid = overlay_grid{size, size};
        draw_night_sky(batch);
        draw_menu_ground(batch, hill, 1);
        draw_menu_logo(batch, text, hill, 1);
        const rgba_image picture = rasterize_overlay_batch(batch, sky_low);
        if (!replace_text_file(output / ("screen_" + std::to_string(size) + ".bmp"), encode_bmp(picture))) { return 1; }
    }
    return 0;
}
