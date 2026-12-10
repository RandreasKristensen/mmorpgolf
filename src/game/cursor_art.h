#pragma once

// The mouse cursor drawn on the picture while the mouse is free
// (interface/cursor.json): pixel art for each kind and size, '#' its outline
// and 'o' its fill in the cursor colour setting's pair, other marks fixed
// accents. `sizes` and `colours` are the cursor size and colour settings'
// values in order. `ai_generated` says who drew it (docs/content_rules.md).

#include "game/pixel_icon.h"

#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

inline constexpr const char* cursor_art_path = "interface/cursor.json";
inline constexpr char cursor_outline_mark = '#';
inline constexpr char cursor_fill_mark = 'o';

enum class cursor_kind { pointer, hand };

struct cursor_sprite {
    pixel_icon icon;  // its accents' colours only
    glm::ivec2 hotspot{0};  // the pixel that points, x right and y down from the top left
    int scale = 1;  // UI pixels per sprite pixel
};

struct cursor_size {
    cursor_sprite pointer;
    cursor_sprite hand;
};

struct cursor_colours {
    glm::vec3 fill{0.0f};
    glm::vec3 outline{0.0f};
};

struct cursor_art {
    bool ai_generated = false;
    std::vector<cursor_size> sizes;
    std::vector<cursor_colours> colours;
};

// nullopt without a size or colour, with ragged rows, a mark with no colour,
// or a hotspot off the sprite or on a clear pixel.
std::optional<cursor_art> parse_cursor_art_from_text(const std::string& text);

// The sprite of `kind` at size `size` with colour `colour`, its outline and
// fill coloured in; indices out of range are clamped.
cursor_sprite coloured_cursor(const cursor_art& art, int size, int colour, cursor_kind kind);
