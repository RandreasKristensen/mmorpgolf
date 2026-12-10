#include "game/cursor_art.h"

#include "game/json_util.h"

#include <algorithm>
#include <cstddef>
#include <map>

namespace {
std::optional<cursor_sprite> parse_sprite(const json& art, const char* kind, const std::map<char, glm::vec3>& accents,
                                          const int scale) {
    const json* sprite = json_object(art, kind);
    const json* hotspot = sprite ? json_array(*sprite, "hotspot") : nullptr;
    if (hotspot == nullptr || hotspot->size() != 2) {
        return std::nullopt;
    }
    const std::optional<int> x = json_int((*hotspot)[0]);
    const std::optional<int> y = json_int((*hotspot)[1]);
    cursor_sprite parsed{pixel_icon{"", false, json_string_array(*sprite, "rows"), accents}, glm::ivec2(x.value_or(-1), y.value_or(-1)), scale};
    const std::vector<std::string>& rows = parsed.icon.rows;
    if (rows.empty() || rows.front().empty()) {
        return std::nullopt;
    }
    for (const std::string& row : rows) {
        if (row.size() != rows.front().size()) {
            return std::nullopt;
        }
        for (const char mark : row) {
            if (mark != '.' && mark != cursor_outline_mark && mark != cursor_fill_mark && accents.count(mark) == 0) {
                return std::nullopt;
            }
        }
    }
    const glm::ivec2 at = parsed.hotspot;
    if (at.x < 0 || at.y < 0 || at.y >= pixel_icon_height(parsed.icon) || at.x >= pixel_icon_width(parsed.icon) ||
        rows[static_cast<std::size_t>(at.y)][static_cast<std::size_t>(at.x)] == '.') {
        return std::nullopt;
    }
    return parsed;
}
}

std::optional<cursor_art> parse_cursor_art_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    const std::optional<bool> ai_generated = root ? json_bool(*root, "ai_generated") : std::nullopt;
    const json* accents_json = root ? json_object(*root, "accents") : nullptr;
    const json* art = root ? json_object(*root, "art") : nullptr;
    const json* sizes = root ? json_array(*root, "sizes") : nullptr;
    const json* colours = root ? json_array(*root, "colours") : nullptr;
    if (!ai_generated || accents_json == nullptr || art == nullptr || sizes == nullptr || colours == nullptr ||
        sizes->empty() || colours->empty()) {
        return std::nullopt;
    }
    std::map<char, glm::vec3> accents;
    for (auto it = accents_json->begin(); it != accents_json->end(); ++it) {
        const std::optional<glm::vec3> color = json_vec3(it.value());
        const char mark = it.key().empty() ? '.' : it.key()[0];
        if (it.key().size() != 1 || mark == '.' || mark == cursor_outline_mark || mark == cursor_fill_mark || !color) {
            return std::nullopt;
        }
        accents[mark] = *color;
    }
    cursor_art parsed;
    parsed.ai_generated = *ai_generated;
    for (const json& size : *sizes) {
        const std::optional<std::string> name = json_string(size, "art");
        const std::optional<int> scale = json_int(size, "scale");
        if (!scale || *scale < 1) {
            return std::nullopt;
        }
        const json* drawn = name ? json_object(*art, name->c_str()) : nullptr;
        const std::optional<cursor_sprite> pointer = drawn ? parse_sprite(*drawn, "pointer", accents, *scale) : std::nullopt;
        const std::optional<cursor_sprite> hand = drawn ? parse_sprite(*drawn, "hand", accents, *scale) : std::nullopt;
        if (!pointer || !hand) {
            return std::nullopt;
        }
        parsed.sizes.push_back(cursor_size{*pointer, *hand});
    }
    for (const json& pair : *colours) {
        const std::optional<glm::vec3> fill = json_vec3(pair, "fill");
        const std::optional<glm::vec3> outline = json_vec3(pair, "outline");
        if (!fill || !outline) {
            return std::nullopt;
        }
        parsed.colours.push_back(cursor_colours{*fill, *outline});
    }
    return parsed;
}

cursor_sprite coloured_cursor(const cursor_art& art, const int size, const int colour, const cursor_kind kind) {
    const auto clamped = [](const int index, const std::size_t count) {
        return static_cast<std::size_t>(std::clamp(index, 0, static_cast<int>(count) - 1));
    };
    const cursor_size& drawn = art.sizes[clamped(size, art.sizes.size())];
    const cursor_colours& colours = art.colours[clamped(colour, art.colours.size())];
    cursor_sprite sprite = kind == cursor_kind::hand ? drawn.hand : drawn.pointer;
    sprite.icon.colors[cursor_outline_mark] = colours.outline;
    sprite.icon.colors[cursor_fill_mark] = colours.fill;
    return sprite;
}
