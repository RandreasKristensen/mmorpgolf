#include "game/text_assets.h"
#include "game/content_files.h"
#include "game/json_util.h"

#include <array>
#include <filesystem>
#include <utility>
#include <glm/vector_relational.hpp>

namespace {
std::optional<swing_dial_style> parse_dial_style(const std::string& source) {
    const auto root = parse_json(source);
    if (!root || !root->is_object()) { return std::nullopt; }
    swing_dial_style style;
    const std::array<std::pair<const char*, float swing_dial_style::*>, 5> numbers{{
        {"right_margin", &swing_dial_style::right_margin}, {"bottom_margin", &swing_dial_style::bottom_margin},
        {"radius", &swing_dial_style::radius}, {"upper_radius_share", &swing_dial_style::upper_radius_share},
        {"face_alpha", &swing_dial_style::face_alpha}}};
    for (const auto& [key, member] : numbers) {
        const auto value = json_float(*root, key);
        if (!value || *value < 0.0f || *value > 1.0f) { return std::nullopt; }
        style.*member = *value;
    }
    if (style.radius <= 0.0f || style.upper_radius_share <= 0.0f) { return std::nullopt; }
    const std::array<std::pair<const char*, glm::vec3 swing_dial_style::*>, 11> colors{{
        {"face", &swing_dial_style::face}, {"rim", &swing_dial_style::rim}, {"ticks", &swing_dial_style::ticks},
        {"track", &swing_dial_style::track}, {"backswing", &swing_dial_style::backswing}, {"window", &swing_dial_style::window},
        {"overswing", &swing_dial_style::overswing}, {"hand_setting", &swing_dial_style::hand_setting},
        {"hand_on_time", &swing_dial_style::hand_on_time}, {"hand_late", &swing_dial_style::hand_late},
        {"hand_early", &swing_dial_style::hand_early}}};
    for (const auto& [key, member] : colors) {
        const auto value = json_vec3(*root, key);
        if (!value || glm::any(glm::lessThan(*value, glm::vec3(0.0f))) ||
            glm::any(glm::greaterThan(*value, glm::vec3(1.0f)))) { return std::nullopt; }
        style.*member = *value;
    }
    return style;
}
}

std::optional<text_assets> parse_text_assets(const std::string& font_json,
                                             const std::string& strings_json,
                                             const std::string& styles_json,
                                             const std::string& dial_json) {
    std::optional<pixel_font_data> font = parse_pixel_font(font_json);
    std::optional<string_table> strings = parse_string_table(strings_json);
    std::optional<text_style_set> styles = parse_text_styles(styles_json);
    const auto dial = parse_dial_style(dial_json);
    if (!font || !strings || !styles || !dial) {
        return std::nullopt;
    }
    return text_assets{std::move(*font), std::move(*strings), std::move(*styles), *dial};
}

std::optional<text_assets> load_text_assets(const std::string& asset_root) {
    const std::filesystem::path root(asset_root);
    const std::optional<std::string> font = read_text_file(root / text_font_path);
    const std::optional<std::string> strings = read_text_file(root / text_strings_path);
    const std::optional<std::string> styles = read_text_file(root / text_styles_path);
    const auto dial = read_text_file(root / swing_dial_style_path);
    if (!font || !strings || !styles || !dial) {
        return std::nullopt;
    }
    return parse_text_assets(*font, *strings, *styles, *dial);
}

std::string lookup_text(const text_assets& text, const char* key) {
    return lookup_text(text.strings, key);
}

std::string format_text(const text_assets& text, const char* key, const std::initializer_list<text_arg> args) {
    return format_text(text.strings, key, args);
}

const text_style& find_text_style(const text_assets& text, const char* name) {
    return find_text_style(text.styles, name);
}
