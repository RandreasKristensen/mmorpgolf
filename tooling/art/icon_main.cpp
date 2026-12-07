// Exports the application's two-line title and small golf-ball mark using the
// menu's own letters, golf balls, shading and grass. No window or GL required.
#include "game/content_files.h"
#include "game/text_assets.h"
#include "game/text_ids.h"
#include "renderer/bmp_image.h"
#include "renderer/menu_logo.h"
#include "renderer/overlay_raster.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <string>

int main(const int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: mmorpgolf-icon <output directory>\n");
        return 1;
    }
    const auto loaded = load_text_assets(MMORPGOLF_ASSETS_DIR);
    if (!loaded) { return 1; }
    const std::string name = lookup_text(*loaded, text_menu_logo_name);
    const std::size_t split = name.find("GOLF");
    if (split == std::string::npos || split == 0) {
        std::fprintf(stderr, "the two-line icon needs a name ending in GOLF\n");
        return 1;
    }
    const std::filesystem::path output(argv[1]);
    for (const bool small : {false, true}) {
        text_assets text = *loaded;
        overlay_batch batch;
        batch.grid = overlay_grid{256, 256};
        ui_rect lower = rect_from_edges(-0.95f, -0.60f, 0.95f, 0.2f);
        if (!small) {
            ui_rect upper = rect_from_edges(-0.95f, 0.0f, 0.95f, 0.98f);
            const menu_logo_layout top = layout_menu_logo(text.font, name.substr(0, split), upper, batch.grid, 1);
            const float pixel = 2.0f / static_cast<float>(batch.grid.height);
            // Both names center themselves; cap GOLF at MMORP's font pixel size.
            const float height = static_cast<float>(text.font.height * top.font_block) * pixel;
            lower = rect_from_edges(-0.95f, -0.5f, 0.95f, -0.5f + height);
            const menu_logo_layout bottom = layout_menu_logo(text.font, name.substr(split), lower, batch.grid, 1);
            if (top.font_block != bottom.font_block) {
                std::fprintf(stderr, "icon rows must use the same letter size\n");
                return 1;
            }
            // Stack at the exposed feet, excluding the upper row's buried padding.
            float foot = top.letters.front().ground;
            for (const menu_logo_letter& letter : top.letters) { foot = std::min(foot, letter.ground); }
            const float close = foot - rect_top(bottom.bounds);
            const float center = -0.5f * (rect_top(top.bounds) + rect_bottom(bottom.bounds) + close);
            upper.center.y += center;
            lower.center.y += close + center;
            draw_menu_ground(batch, lower, 1);
            text.strings.entries[text_menu_logo_name] = name.substr(0, split);
            draw_menu_logo(batch, text, upper, 1);
        } else {
            draw_menu_ground(batch, lower, 1);
        }
        text.strings.entries[text_menu_logo_name] = small ? "O" : name.substr(split);
        draw_menu_logo(batch, text, lower, 1);
        const rgba_image picture = rasterize_overlay_batch(batch, glm::vec3(0.035f, 0.08f, 0.105f));
        if (!replace_text_file(output / (small ? "mark.bmp" : "title.bmp"), encode_bmp(picture))) { return 1; }
    }
    return 0;
}
