#include "doctest.h"

#include "core/mouse_cursor.h"
#include "game/content_files.h"
#include "game/json_util.h"
#include "game/picture_loader.h"
#include "renderer/menu_overlay.h"
#include "renderer/effect_shelf_overlay.h"
#include "renderer/effect_shelf_layout.h"
#include "renderer/mouse_cursor_overlay.h"
#include "renderer/picture_size.h"
#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <glm/common.hpp>
#include <vector>

namespace {
// The UI grids of 720p, 1080p and 4K windows, and a 21:9 one.
std::vector<overlay_grid> grids() {
    const picture_style picture = *load_picture_style(asset_root());
    std::vector<overlay_grid> all;
    for (const auto& [width, height] : std::vector<std::pair<int, int>>{{1280, 720}, {1920, 1080}, {3840, 2160}, {2560, 1080}}) {
        const picture_size size = picture_size_for_window(width, height, picture.scene_lines, picture.ui_lines);
        all.push_back(overlay_grid{size.ui_width, size.ui_height});
    }
    return all;
}

// WCAG's relative luminance of a display colour.
float relative_luminance(const glm::vec3& color) {
    const auto linear = [](const float c) { return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * linear(color.r) + 0.7152f * linear(color.g) + 0.0722f * linear(color.b);
}

float contrast_ratio(const glm::vec3& a, const glm::vec3& b) {
    const float lighter = std::max(relative_luminance(a), relative_luminance(b));
    const float darker = std::min(relative_luminance(a), relative_luminance(b));
    return (lighter + 0.05f) / (darker + 0.05f);
}

std::string shipped_cursor_text() {
    return *read_text_file(asset_root() + "/" + cursor_art_path);
}

const cursor_art& shipped_cursor() {
    return shipped_content().cursor;
}

// Every shipped size of both kinds in the first colour.
std::vector<cursor_sprite> shipped_sprites() {
    std::vector<cursor_sprite> sprites;
    for (std::size_t size = 0; size < shipped_cursor().sizes.size(); ++size) {
        for (const cursor_kind kind : {cursor_kind::pointer, cursor_kind::hand}) {
            sprites.push_back(coloured_cursor(shipped_cursor(), static_cast<int>(size), 0, kind));
        }
    }
    return sprites;
}

// The hotspot pixel's box in overlay clip space.
ui_rect hotspot_cell(const render_mouse_cursor& cursor, const overlay_grid& grid) {
    const ui_rect box = mouse_cursor_box(cursor, grid);
    const glm::vec2 cell = 2.0f / glm::vec2(static_cast<float>(grid.width), static_cast<float>(grid.height)) *
        static_cast<float>(cursor.sprite.scale);
    const float left = rect_left(box) + static_cast<float>(cursor.sprite.hotspot.x) * cell.x;
    const float top = rect_top(box) - static_cast<float>(cursor.sprite.hotspot.y) * cell.y;
    return rect_from_edges(left, top - cell.y, left + cell.x, top);
}
}

TEST_CASE("the shipped cursor has a size and colour per setting value, flagged as drawn by AI") {
    const game_content& content = shipped_content();
    const setting_definition* size = find_setting(content.settings, setting_cursor_size);
    const setting_definition* colour = find_setting(content.settings, setting_cursor_colour);
    REQUIRE(size != nullptr);
    REQUIRE(colour != nullptr);
    CHECK(size->tab == "screen");
    CHECK(colour->tab == "screen");
    CHECK(size->value_keys.size() == content.cursor.sizes.size());
    CHECK(colour->value_keys.size() == content.cursor.colours.size());
    // Medium by default: a little larger than the system's arrow, for the TV's blur.
    CHECK(size->default_value == 1);
    CHECK(content.cursor.sizes[1].pointer.icon.rows.size() > content.cursor.sizes[0].pointer.icon.rows.size());
    CHECK(content.cursor.ai_generated);
}

TEST_CASE("every cursor colour stands out from its outline by brightness alone") {
    for (const cursor_colours& colours : shipped_cursor().colours) {
        CHECK(contrast_ratio(colours.fill, colours.outline) >= 4.5f);
    }
}

TEST_CASE("the pointer's tip is the top left pixel and every sprite points at an outline pixel") {
    for (const cursor_size& size : shipped_cursor().sizes) {
        CHECK(size.pointer.hotspot == glm::ivec2(0, 0));
        for (const cursor_sprite* sprite : {&size.pointer, &size.hand}) {
            const char mark = sprite->icon.rows[static_cast<std::size_t>(sprite->hotspot.y)][static_cast<std::size_t>(sprite->hotspot.x)];
            CHECK(mark == cursor_outline_mark);
        }
    }
}

TEST_CASE("cursor art is refused with ragged rows, an uncoloured mark, or a hotspot off the drawing") {
    REQUIRE(parse_cursor_art_from_text(shipped_cursor_text()).has_value());
    json art = *parse_json(shipped_cursor_text());

    json ragged = art;
    ragged["art"]["small"]["pointer"]["rows"][1] = "##";
    CHECK(!parse_cursor_art_from_text(ragged.dump()));

    json unknown = art;
    unknown["art"]["small"]["hand"]["rows"][0] = "....x.....";
    CHECK(!parse_cursor_art_from_text(unknown.dump()));

    json clear_hotspot = art;
    clear_hotspot["art"]["small"]["pointer"]["hotspot"] = json::array({3, 0});
    CHECK(!parse_cursor_art_from_text(clear_hotspot.dump()));

    json off_sprite = art;
    off_sprite["art"]["small"]["pointer"]["hotspot"] = json::array({0, 40});
    CHECK(!parse_cursor_art_from_text(off_sprite.dump()));

    json no_colours = art;
    no_colours["colours"] = json::array();
    CHECK(!parse_cursor_art_from_text(no_colours.dump()));
}

TEST_CASE("the drawn cursor's hotspot is on the UI pixel the hit tests use, the pointer below and right of it") {
    for (const overlay_grid& grid : grids()) {
        for (const glm::vec2 mouse : {glm::vec2(0.0f), glm::vec2(-0.97f, 0.95f), glm::vec2(0.93f, -0.9f), glm::vec2(0.313f, 0.271f)}) {
            for (const cursor_sprite& sprite : shipped_sprites()) {
                const render_mouse_cursor cursor{mouse, sprite};
                const ui_rect cell = hotspot_cell(cursor, grid);
                CHECK(mouse.x >= rect_left(cell) - 0.000001f);
                CHECK(mouse.x < rect_right(cell));
                CHECK(mouse.y <= rect_top(cell) + 0.000001f);
                CHECK(mouse.y > rect_bottom(cell));
            }
            const render_mouse_cursor pointer{mouse, coloured_cursor(shipped_cursor(), 1, 0, cursor_kind::pointer)};
            const ui_rect box = mouse_cursor_box(pointer, grid);
            // A flipped axis would put the arrow above or left of the mouse.
            CHECK(box.center.x > mouse.x);
            CHECK(box.center.y < mouse.y);
            CHECK(rect_top(box) + 0.000001f >= mouse.y);
            CHECK(rect_left(box) - 0.000001f <= mouse.x);
        }
    }
}

TEST_CASE("the drawn cursor is as many UI pixels as its rows at every window size, twice that extra large") {
    const cursor_sprite medium = coloured_cursor(shipped_cursor(), 1, 0, cursor_kind::pointer);
    const cursor_sprite extra_large = coloured_cursor(shipped_cursor(), 3, 0, cursor_kind::pointer);
    CHECK(medium.icon.rows == extra_large.icon.rows);
    CHECK(extra_large.scale == 2 * medium.scale);
    for (const overlay_grid& grid : grids()) {
        const ui_rect box = mouse_cursor_box(render_mouse_cursor{glm::vec2(0.0f), medium}, grid);
        const float rows = box.half_size.y * static_cast<float>(grid.height);
        CHECK(near(rows, static_cast<float>(medium.icon.rows.size()), 1.0e-4f));
        const ui_rect large = mouse_cursor_box(render_mouse_cursor{glm::vec2(0.0f), extra_large}, grid);
        CHECK(near(large.half_size.y, box.half_size.y * 2.0f));
    }
}

TEST_CASE("the cursor is drawn in the chosen colour, its hotspot in the outline") {
    const overlay_grid grid = grids()[1];
    for (std::size_t colour = 0; colour < shipped_cursor().colours.size(); ++colour) {
        const cursor_colours& colours = shipped_cursor().colours[colour];
        const render_mouse_cursor cursor{glm::vec2(0.1f, 0.2f), coloured_cursor(shipped_cursor(), 1, static_cast<int>(colour), cursor_kind::pointer)};
        overlay_batch batch;
        batch.grid = grid;
        draw_mouse_cursor(batch, cursor);
        REQUIRE(batch.vertices.size() >= overlay_vertices_per_quad);
        const glm::vec2 hotspot = hotspot_cell(cursor, grid).center;
        bool outline_on_hotspot = false;
        bool fill_drawn = false;
        for (std::size_t quad = 0; quad + overlay_vertices_per_quad <= batch.vertices.size(); quad += overlay_vertices_per_quad) {
            glm::vec2 low(10.0f);
            glm::vec2 high(-10.0f);
            for (std::size_t v = quad; v < quad + overlay_vertices_per_quad; ++v) {
                low = glm::min(low, batch.vertices[v].position);
                high = glm::max(high, batch.vertices[v].position);
            }
            const glm::vec3 color(batch.vertices[quad].color);
            fill_drawn = fill_drawn || color == colours.fill;
            if (hotspot.x > low.x && hotspot.x < high.x && hotspot.y > low.y && hotspot.y < high.y) {
                outline_on_hotspot = color == colours.outline;
            }
        }
        CHECK(outline_on_hotspot);
        CHECK(fill_drawn);
    }
}

TEST_CASE("the cursor shows only with a free mouse, as the hand over what a click works") {
    const game_content& content = shipped_content();
    settings_values values;
    render_data data;
    CHECK(!mouse_cursor_for(content.cursor, values, content.settings, data, std::nullopt));

    const glm::vec2 mouse(0.4f, -0.3f);
    const std::optional<render_mouse_cursor> pointer = mouse_cursor_for(content.cursor, values, content.settings, data, mouse);
    REQUIRE(pointer);
    CHECK(pointer->position == mouse);
    CHECK(pointer->sprite.icon.rows == content.cursor.sizes[1].pointer.icon.rows);
    CHECK(pointer->sprite.icon.colors.at(cursor_fill_mark) == content.cursor.colours[0].fill);

    data.mouse_on_clickable = true;
    const std::optional<render_mouse_cursor> hand = mouse_cursor_for(content.cursor, values, content.settings, data, mouse);
    REQUIRE(hand);
    CHECK(hand->sprite.icon.rows == content.cursor.sizes[1].hand.icon.rows);

    // The size and colour settings pick the art.
    values[setting_cursor_size] = 2;
    values[setting_cursor_colour] = 5;
    data.mouse_on_clickable = false;
    const std::optional<render_mouse_cursor> chosen = mouse_cursor_for(content.cursor, values, content.settings, data, mouse);
    REQUIRE(chosen);
    CHECK(chosen->sprite.icon.rows == content.cursor.sizes[2].pointer.icon.rows);
    CHECK(chosen->sprite.icon.colors.at(cursor_outline_mark) == content.cursor.colours[5].outline);
}

TEST_CASE("over a menu's tile the cursor is the hand, beside it the pointer") {
    const game_content& content = shipped_content();
    render_data data;
    data.startup_menu.screen = startup_menu_screen::main;
    data.startup_menu.tiles.resize(3);
    const int count = static_cast<int>(data.startup_menu.tiles.size());
    const glm::vec2 on_tile = startup_tile_center(startup_menu_screen::main, 1, count);
    const glm::vec2 beside = on_tile + glm::vec2(startup_tile_half_size(startup_menu_screen::main, count, 1).x * 1.5f, 0.0f);
    const auto kind_at = [&](const glm::vec2 point) {
        return mouse_cursor_for(content.cursor, {}, content.settings, data, point)->sprite.icon.rows;
    };
    CHECK(kind_at(on_tile) == content.cursor.sizes[1].hand.icon.rows);
    CHECK(kind_at(beside) == content.cursor.sizes[1].pointer.icon.rows);
    // A day's heading is never clicked.
    data.startup_menu.tiles[1].heading = true;
    CHECK(kind_at(on_tile) == content.cursor.sizes[1].pointer.icon.rows);
}

TEST_CASE("effect tooltips clear every custom cursor size") {
    const auto& text = shipped_text_assets();
    for (const overlay_grid& grid : grids()) {
        const auto shelf = layout_effect_shelf(1, grid, 1);
        const glm::vec2 mouse = shelf.squares.front().center;
        for (const auto& sprite : shipped_sprites()) {
            const ui_rect box = mouse_cursor_box(render_mouse_cursor{mouse, sprite}, grid);
            render_effect_square square;
            const auto tooltip = layout_effect_tooltip(text, square, shelf.squares.front(), mouse, grid, box);
            CHECK(rect_top(tooltip.panel) < rect_bottom(box));
        }
    }
}
