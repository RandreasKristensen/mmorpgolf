#include "renderer/menu_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
bool single_column(const startup_menu_screen screen) {
    return screen == startup_menu_screen::main || screen == startup_menu_screen::confirm ||
        screen == startup_menu_screen::form || screen == startup_menu_screen::settings || screen == startup_menu_screen::account;
}

// The course book's cards: a column, the least width that fits a card's two
// lines (name and figures, then time, season and carts) beside its hole.
constexpr int card_rows = 4;
constexpr float card_pitch = 0.27f;
constexpr float card_top = 0.32f;
constexpr glm::vec2 card_half_size{0.80f, 0.125f};

// A single column runs down from its top edge to above the footer. Main
// and confirm columns start under the subtitle; form columns under the form.
constexpr float column_top = 0.355f;
constexpr float form_column_top = -0.125f;
constexpr float column_bottom = -0.775f;
constexpr float column_pitch = 0.24f;
constexpr float column_half_width = 0.42f;
constexpr float column_half_height = 0.095f;
// The least space between two tiles when they close up.
constexpr float column_min_gap = 0.02f;

// The account tab's lone tile is a code screen's DONE, under the code.
float column_top_for(const startup_menu_screen screen, const int count) {
    const bool under_code = screen == startup_menu_screen::account && count == 1;
    return screen == startup_menu_screen::form || under_code ? form_column_top
        : screen == startup_menu_screen::settings || screen == startup_menu_screen::account ? 0.23f : column_top;
}

// Tile spacing: the usual pitch, or less when that many tiles would run
// past the bottom. Tiles shrink with it, giving up their gap first.
float column_pitch_for(const startup_menu_screen screen, const int count) {
    if (screen == startup_menu_screen::form || count <= 1) {
        return column_pitch;
    }
    const float top = column_top_for(screen, count);
    return std::min(column_pitch, (top - column_bottom + column_min_gap) / static_cast<float>(count));
}

}

bool startup_is_picker(const startup_menu_screen screen) {
    return screen == startup_menu_screen::course_picker || screen == startup_menu_screen::tee_book ||
        screen == startup_menu_screen::course_book;
}

int startup_picker_columns(const startup_menu_screen screen) {
    return screen == startup_menu_screen::course_book ? 1 : 3;
}

int startup_menu_words(const startup_menu_screen screen) {
    return screen == startup_menu_screen::main ? 3 : screen == startup_menu_screen::pause ? 5 : 0;
}

int startup_picker_rows(const startup_menu_screen screen) {
    return screen == startup_menu_screen::course_book ? card_rows : 3;
}

glm::vec2 startup_tile_center(const startup_menu_screen screen, const int index, const int count) {
    if (screen == startup_menu_screen::main || screen == startup_menu_screen::pause) {
        // The main menu's words sit centred to the eye (a little above the
        // middle) between the logo and its icons.
        const bool main = screen == startup_menu_screen::main;
        const int words = startup_menu_words(screen);
        if (index < words) { return glm::vec2(0.0f, (main ? -0.10f : 0.31f) - static_cast<float>(index) * (main ? 0.18f : 0.17f)); }
        const float icons = static_cast<float>(std::max(1, count - words));
        return glm::vec2((static_cast<float>(index - words) - (icons - 1.0f) * 0.5f) * (main ? 0.20f : 0.24f), main ? -0.80f : -0.62f);
    }
    if (screen == startup_menu_screen::licences) {
        return glm::vec2((static_cast<float>(index) - 1.0f) * 0.45f, -0.77f);
    }
    if (screen == startup_menu_screen::course_book) {
        return glm::vec2(0.0f, card_top - static_cast<float>(index) * card_pitch);
    }
    if (single_column(screen)) {
        const float top = column_top_for(screen, count);
        const float pitch = column_pitch_for(screen, count);
        return glm::vec2(0.0f, top - startup_tile_half_size(screen, count).y - static_cast<float>(index) * pitch);
    }

    constexpr int columns = 3;
    const int row = index / columns;
    const int column = index % columns;
    return glm::vec2(-0.58f + static_cast<float>(column) * 0.58f,
                     (screen == startup_menu_screen::tee_book ? 0.28f : 0.36f) - static_cast<float>(row) * 0.38f);
}

glm::vec2 startup_tile_half_size(const startup_menu_screen screen, const int count, const int index) {
    if (screen == startup_menu_screen::main || screen == startup_menu_screen::pause) {
        const float icon_half = screen == startup_menu_screen::main ? 0.06f : 0.075f;
        return index < startup_menu_words(screen) ? glm::vec2(0.35f, 0.07f) : glm::vec2(icon_half);
    }
    if (screen == startup_menu_screen::licences) { return glm::vec2(0.20f, 0.06f); }
    if (screen == startup_menu_screen::course_book) {
        return card_half_size;
    }
    if (!single_column(screen)) {
        return glm::vec2(0.25f, 0.165f);
    }
    return glm::vec2(column_half_width,
                     std::min(column_half_height, 0.5f * (column_pitch_for(screen, count) - column_min_gap)));
}

int startup_tile_at(const startup_menu_screen screen, const int count, const glm::vec2 point) {
    for (int i = 0; i < count; ++i) {
        const glm::vec2 half = startup_tile_half_size(screen, count, i);
        const glm::vec2 center = startup_tile_center(screen, i, count);
        if (std::abs(point.x - center.x) <= half.x && std::abs(point.y - center.y) <= half.y) {
            return i;
        }
    }
    return -1;
}

bool startup_menu_clickable_at(const render_startup_menu& menu, const glm::vec2 point) {
    if (menu.screen == startup_menu_screen::none) {
        return false;
    }
    const int tile = startup_tile_at(menu.screen, static_cast<int>(menu.tiles.size()), point);
    if (tile >= 0 && !menu.tiles[static_cast<std::size_t>(tile)].heading) {
        return true;
    }
    return !menu.tabs.empty() && startup_tab_at(static_cast<int>(menu.tabs.size()), point) >= 0;
}

ui_rect startup_tab_box(const int index, const int count) {
    constexpr int columns = 3;
    const int row = index / columns;
    const int in_row = std::min(columns, count - row * columns);
    const float x = (static_cast<float>(index % columns) - static_cast<float>(in_row - 1) * 0.5f) * 0.59f;
    return ui_rect{glm::vec2(x, 0.60f - static_cast<float>(row) * 0.14f), glm::vec2(0.28f, 0.05f)};
}

int startup_tab_at(const int count, const glm::vec2 point) {
    for (int i = 0; i < count; ++i) { if (rect_contains(startup_tab_box(i, count), point)) { return i; } }
    return -1;
}

