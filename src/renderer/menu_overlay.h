#pragma once

// Startup menus (main, help, hole/course pickers, the online forms, confirm)
// drawn into the overlay batch. GL-free. The tile layout functions are
// shared with the menu flow's mouse hit test (core/startup_flow) so the two
// can't drift apart.

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "game/lighting_loader.h"
#include "game/message_severity.h"
#include "game/pixel_icon.h"
#include "game/text_assets.h"
#include "physics/material_zone.h"
#include "renderer/overlay_batch.h"
#include "renderer/text_input.h"
#include "renderer/ui_rect.h"

enum class startup_menu_screen {
    none,
    main,
    pause,
    settings,
    account,
    licences,
    help,
    course_picker,
    tee_book,    // the times of one course: a grid of tiles
    course_book,  // the courses to choose from: a column of wide cards
    form,    // a message, a text field or a code, then a column of tiles
    confirm  // laid out like main
};

// A course's holes as placed on it (world XZ), simplified for a course card's
// small map: built once with the catalog.
struct render_course_preview {
    struct ribbon {
        std::vector<glm::vec3> points;
        float width = 0.0f;
    };
    struct patch {
        material_zone_type type = material_zone_type::unknown;
        std::array<glm::vec2, 3> corners{};
    };
    std::vector<ribbon> fairways;  // the holes whose ribbon is fairway
    std::vector<patch> patches;    // the zones' triangles, fairways first
    std::vector<glm::vec3> pins;
    std::vector<glm::vec3> tees;   // hole 1's first
    std::vector<glm::vec3> outline;  // what the map turns and fits (placed_holes_outline)
};

// A course card's figure on line two: an icon and its words.
struct render_tile_badge {
    pixel_icon icon;
    std::string label;
};

struct render_startup_tile {
    std::string title;
    std::string subtitle;
    bool selected = false;
    // A day's heading, drawn without a tile and never selected.
    bool heading = false;
    // A course_book card: its map at the left, line one the title and the
    // figures at its right, line two the badges and then the subtitle.
    std::string figures;
    std::optional<render_course_preview> course_map;
    std::vector<render_tile_badge> badges;
    std::optional<pixel_icon> icon = std::nullopt;
};

struct render_startup_menu {
    startup_menu_screen screen = startup_menu_screen::none;
    std::string title;
    std::string subtitle;
    // A status line under the subtitle; on the pickers it replaces the subtitle.
    // Set text and severity together (set_message).
    std::string message;
    message_severity severity = message_severity::status;
    // Form screens: a text field, or a code shown large.
    std::optional<text_input_state> field;
    std::string code;
    float cursor_time = 0.0f;  // the field's cursor blinks with it
    std::vector<render_startup_tile> tiles;
    // A list that scrolls: more of it above the first tile, or below the
    // last but one (the last is BACK); on a picker above or below its grid
    // of tiles. Shown by arrows beside them.
    bool more_above = false;
    bool more_below = false;
    std::vector<std::string> tabs;
    int selected_tab = 0;
    std::string body;
};

// Replaces the status line: its text and its severity, never one without the other.
inline void set_message(render_startup_menu& menu, std::string text, const message_severity severity) {
    menu.message = std::move(text);
    menu.severity = severity;
}

// Tile layout in overlay clip space for `count` tiles: a single column on
// the main, form and confirm screens (closer together when there are many),
// a grid of three by three in a box on the pickers, a column of four cards on
// the course book.
int startup_picker_columns(startup_menu_screen screen);
int startup_picker_rows(startup_menu_screen screen);
// How many of the main or pause menu's tiles are words (the rest are its
// icon row); none on other screens.
int startup_menu_words(startup_menu_screen screen);
bool startup_is_picker(startup_menu_screen screen);
glm::vec2 startup_tile_center(startup_menu_screen screen, int index, int count);
glm::vec2 startup_tile_half_size(startup_menu_screen screen, int count, int index = 0);
ui_rect startup_tab_box(int index, int count);
int startup_tab_at(int count, glm::vec2 point);
// Index of the tile under `point` (overlay clip space), or -1.
int startup_tile_at(startup_menu_screen screen, int count, glm::vec2 point);
// Whether a click at `point` lands on one of `menu`'s tiles (not a heading) or tabs.
bool startup_menu_clickable_at(const render_startup_menu& menu, glm::vec2 point);

// The main menu's font pixel in UI pixels, which its ground, logo and sky
// are shaded in; 0 on every other screen.
int startup_menu_block(const overlay_grid& grid, const text_assets& text, const render_startup_menu& menu);

// Course cards' maps are drawn in the `ground` colours.
void draw_startup_menu(overlay_batch& batch, const text_assets& text, const render_startup_menu& menu,
                       const ground_colors& ground);
// The loading notice, without a logo while its live background is unavailable.
void draw_loading_screen(overlay_batch& batch, const text_assets& text);
