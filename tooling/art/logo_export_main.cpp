// Exports the game's title artwork and menu overlays without opening a window.
#include <array>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <utility>

#include <glm/vec3.hpp>

#include "game/content_files.h"
#include "game/pixel_icon.h"
#include "game/text_assets.h"
#include "game/text_ids.h"
#include "renderer/bmp_image.h"
#include "renderer/menu_logo.h"
#include "renderer/menu_overlay.h"
#include "renderer/overlay_raster.h"
#include "renderer/pixel_font.h"
#include "renderer/terrain_palette.h"

int main(const int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: mmorpgolf-logo <assets> <output-directory>\n";
        return 1;
    }
    const std::filesystem::path assets(argv[1]);
    const std::filesystem::path output(argv[2]);
    const auto text = load_text_assets(assets.string());
    if (!text) {
        std::cerr << "Cannot load title text and font\n";
        return 1;
    }
    render_startup_menu menu;
    menu.screen = startup_menu_screen::main;
    const std::array<const char*, 6> labels{{text_menu_main_play_offline, text_menu_main_play_online, text_menu_main_quit,
                                          text_menu_main_settings, text_menu_main_help, text_menu_licences_title}};
    const std::array<const char*, 6> icons{{"", "", "", "menu_settings", "menu_controls", "menu_licences"}};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        render_startup_tile tile;
        tile.title = lookup_text(*text, labels[i]);
        tile.selected = i == 0;
        if (icons[i][0] != '\0') {
            const auto body = read_text_file(assets / pixel_icons_path / (std::string(icons[i]) + ".json"));
            tile.icon = body ? parse_pixel_icon_from_text(*body) : std::nullopt;
            if (!tile.icon) {
                std::cerr << "Cannot load menu icon: " << icons[i] << '\n';
                return 1;
            }
        }
        menu.tiles.push_back(std::move(tile));
    }
    const overlay_grid grid{640, 360};
    const ui_rect word_box{startup_tile_center(menu.screen, 0, 6), startup_tile_half_size(menu.screen, 6, 0)};
    const int block = layout_text(text->font, find_text_style(*text, style_tile_label), menu.tiles.front().title,
                                  word_box, grid).scale;
    overlay_batch logo;
    logo.grid = grid;
    draw_menu_ground(logo, title_logo_box, block);
    draw_menu_logo(logo, *text, title_logo_box, block);
    overlay_batch main_menu;
    main_menu.grid = grid;
    draw_startup_menu(main_menu, *text, menu, ground_colors{});
    overlay_batch loading;
    loading.grid = grid;
    draw_loading_screen(loading, *text);
    const auto save = [&](const char* name, const overlay_batch& batch, const glm::vec3 background) {
        return replace_text_file(output / name, encode_bmp(rasterize_overlay_batch(batch, background)));
    };
    if (!save("logo_black.bmp", logo, glm::vec3(0.0f)) || !save("logo_white.bmp", logo, glm::vec3(1.0f)) ||
        !save("menu.bmp", main_menu, glm::vec3(0.06f, 0.07f, 0.06f)) ||
        !save("loading.bmp", loading, glm::vec3(0.06f, 0.07f, 0.06f))) {
        std::cerr << "Cannot write logo images\n";
        return 1;
    }
    // The website keeps a short strip of the same grass beneath the buried feet.
    const int grass_bottom = static_cast<int>((1.0f - rect_bottom(title_logo_box)) * 0.5f * grid.height) + 6 * block;
    if (!replace_text_file(output / "grass_bottom.txt", std::to_string(grass_bottom))) { return 1; }
    return 0;
}
