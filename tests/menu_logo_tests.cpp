#include "doctest.h"

#include <cstddef>
#include <utility>
#include <vector>

#include "game/picture_loader.h"
#include "game/text_ids.h"
#include "renderer/menu_logo.h"
#include "renderer/menu_overlay.h"
#include "renderer/menu_panel.h"
#include "renderer/overlay_raster.h"
#include "renderer/picture_size.h"
#include "renderer/pixel_font.h"
#include "test_support.h"

namespace {
std::vector<overlay_grid> logo_grids() {
    const picture_style picture = *load_picture_style(asset_root());
    std::vector<overlay_grid> grids;
    for (const auto& [width, height] : std::vector<std::pair<int, int>>{{1440, 1080}, {1920, 1080}, {2560, 1080}}) {
        const picture_size size = picture_size_for_window(width, height, picture.scene_lines, picture.ui_lines);
        grids.push_back(overlay_grid{size.ui_width, size.ui_height});
    }
    return grids;
}

const ui_rect logo_box = rect_from_edges(-0.95f, 0.14f, 0.95f, 0.98f);
constexpr int block = 3;

float brightness(const rgba_image& image, const glm::vec2 clip) {
    const int x = static_cast<int>((clip.x + 1.0f) * 0.5f * static_cast<float>(image.width));
    const int y = static_cast<int>((clip.y + 1.0f) * 0.5f * static_cast<float>(image.height));
    const std::size_t at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) * 4U;
    return static_cast<float>(image.pixels[at]) + static_cast<float>(image.pixels[at + 1]) + static_cast<float>(image.pixels[at + 2]);
}
}  // namespace

TEST_CASE("the logo stands in its hill: the middle highest, every foot sunk in the grass, each O a golf ball") {
    const text_assets& text = shipped_text_assets();
    for (const overlay_grid& grid : logo_grids()) {
        const menu_logo_layout layout = layout_menu_logo(text.font, "MMORPGOLF", logo_box, grid, block);
        REQUIRE(layout.letters.size() == 9U);
        CHECK(layout.font_block >= 2);
        for (std::size_t i = 1; i < layout.letters.size(); ++i) {
            CHECK(rect_left(layout.letters[i].face) > rect_right(layout.letters[i - 1].face));
        }
        // Clip y is up: the hill under the middle letter is above the ends'.
        CHECK(layout.letters[4].ground > layout.letters.front().ground);
        CHECK(layout.letters[4].ground > layout.letters.back().ground);
        for (const menu_logo_letter& letter : layout.letters) {
            CHECK(rect_bottom(letter.face) < letter.ground);
            CHECK(rect_top(letter.face) > letter.ground);
            CHECK(letter.ground >= layout.grass_line);
        }
        CHECK(layout.letters[2].ball);
        CHECK(layout.letters[6].ball);
        CHECK(!layout.letters[3].ball);
        CHECK(rect_left(layout.bounds) > -1.0f);
        CHECK(rect_right(layout.bounds) < 1.0f);
        CHECK(rect_top(layout.bounds) < rect_top(logo_box));
    }
}

TEST_CASE("the logo's golf balls are lit from the upper left, at every aspect") {
    const text_assets& text = shipped_text_assets();
    for (const overlay_grid& grid : logo_grids()) {
        overlay_batch batch;
        batch.grid = grid;
        draw_menu_ground(batch, logo_box, block);
        draw_menu_logo(batch, text, logo_box, block);
        REQUIRE(!batch.vertices.empty());
        const rgba_image image = rasterize_overlay_batch(batch, glm::vec3(0.0f));
        const menu_logo_layout layout = layout_menu_logo(text.font, lookup_text(text, text_menu_logo_name), logo_box, grid, block);
        for (const menu_logo_letter& letter : layout.letters) {
            if (!letter.ball) { continue; }
            const glm::vec2 lit = letter.face.center + letter.face.half_size * glm::vec2(-0.45f, 0.45f);
            const glm::vec2 shaded = letter.face.center + letter.face.half_size * glm::vec2(0.45f, -0.25f);
            CHECK(brightness(image, lit) > brightness(image, shaded));
        }
    }
}

TEST_CASE("the logo's L keeps a visible foot above the grass at every aspect") {
    const text_assets& text = shipped_text_assets();
    for (const overlay_grid& grid : logo_grids()) {
        overlay_batch batch;
        batch.grid = grid;
        draw_menu_ground(batch, logo_box, block);
        draw_menu_logo(batch, text, logo_box, block);
        const rgba_image image = rasterize_overlay_batch(batch, glm::vec3(0.0f));
        const menu_logo_layout layout = layout_menu_logo(text.font, "MMORPGOLF", logo_box, grid, block);
        const ui_rect& letter = layout.letters[7].face;
        const float font_pixel = 2.0f * static_cast<float>(layout.font_block * block) / static_cast<float>(grid.height);
        const float font_width = 2.0f * static_cast<float>(layout.font_block * block) / static_cast<float>(grid.width);
        const float foot_x = rect_left(letter) + 1.5f * font_width;
        CHECK(brightness(image, glm::vec2(foot_x, rect_bottom(letter) + 1.9f * font_pixel)) > 500.0f);
        CHECK(brightness(image, glm::vec2(foot_x, rect_bottom(letter) + 2.5f * font_pixel)) < 500.0f);
    }
}

TEST_CASE("the logo's menu divot is a hollow lit on its lower right wall") {
    const ui_rect words{glm::vec2(0.0f, -0.28f), glm::vec2(0.25f, 0.25f)};
    for (const overlay_grid& grid : logo_grids()) {
        overlay_batch batch;
        batch.grid = grid;
        draw_menu_divot(batch, words, block);
        const rgba_image image = rasterize_overlay_batch(batch, glm::vec3(0.0f));
        const glm::vec2 half = words.half_size + glm::vec2(20.0f / static_cast<float>(grid.width),
                                                         20.0f / static_cast<float>(grid.height));
        CHECK(brightness(image, words.center + half * glm::vec2(0.6f, -0.6f)) >
              brightness(image, words.center + half * glm::vec2(-0.6f, 0.6f)));
    }
}

TEST_CASE("the logo's menu puts a lit tee left of each selected word with a clear gap") {
    const text_assets& text = shipped_text_assets();
    for (const overlay_grid& grid : logo_grids()) {
        for (int selected = 0; selected < 3; ++selected) {
            render_startup_menu menu;
            menu.screen = startup_menu_screen::main;
            const char* labels[] = {text_menu_main_play_offline, text_menu_main_play_online, text_menu_main_quit,
                                    text_menu_main_settings, text_menu_main_help, text_menu_licences_title};
            for (int i = 0; i < 6; ++i) {
                render_startup_tile tile;
                tile.title = lookup_text(text, labels[i]);
                tile.selected = i == selected;
                menu.tiles.push_back(tile);
            }
            const ui_rect box{startup_tile_center(menu.screen, selected, 6), startup_tile_half_size(menu.screen, 6, selected)};
            const text_layout word = layout_text(text.font, find_text_style(text, style_tile_label),
                                                 menu.tiles[static_cast<std::size_t>(selected)].title, box, grid);
            const glm::vec2 cell(2.0f * static_cast<float>(word.scale) / static_cast<float>(grid.width),
                                 2.0f * static_cast<float>(word.scale) / static_cast<float>(grid.height));
            // Three pixels of air, then a ball six pixels wide, two pixels above the word's middle.
            const glm::vec2 ball(rect_left(word.bounds) - 6.0f * cell.x, word.bounds.center.y + 2.0f * cell.y);
            overlay_batch batch;
            batch.grid = grid;
            draw_startup_menu(batch, text, menu, ground_colors{});
            const rgba_image image = rasterize_overlay_batch(batch, glm::vec3(0.0f));
            CHECK(brightness(image, ball + cell * glm::vec2(-1.0f, 1.0f)) > 500.0f);
            CHECK(brightness(image, ball + cell * glm::vec2(-1.0f, 1.0f)) >
                  brightness(image, ball + cell * glm::vec2(1.0f, -1.0f)));
            CHECK(brightness(image, glm::vec2(rect_left(word.bounds) - cell.x, ball.y)) < 400.0f);
        }
    }
}
