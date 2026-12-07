#include "core/startup_flow.h"
#include "game/content_files.h"
#include "game/json_util.h"
#include "game/pixel_font_data.h"
#include "game/hole_sign.h"
#include "game/text_ids.h"
#include <cmath>
#include <utility>

namespace {
render_hole_preview make_hole_preview(const hole_data& hole) {
    render_hole_preview preview;
    preview.tee_position = hole.tee_position;
    preview.pin_position = hole.pin_position;
    preview.control_points = hole.spline.control_points;
    preview.fairway_width = ribbon_paints_fairway(hole) ? hole.spline.width : 0.0f;
    preview.material_zones = hole.material_zones;
    return preview;
}

std::optional<startup_course_option> make_course_option(const std::string& asset_root, const course_definition& course,
                                                        const float meters_per_world_unit, std::string& error) {
    startup_course_option option;
    option.course = course;
    std::vector<hole_data> holes;
    for (std::size_t i = 0; i < course.holes.size(); ++i) {
        const std::string path = course_hole_path(asset_root, course, i);
        const std::optional<hole_data> hole = load_hole_from_file(path);
        if (!hole) {
            error = "course " + course.id + ": hole file " + path + " cannot be read";
            return std::nullopt;
        }
        option.total_par += hole->par;
        if (i == 0) {
            option.preview = make_hole_preview(*hole);
        }
        holes.push_back(*hole);
    }
    option.length_meters = play_length_meters(holes, meters_per_world_unit);
    return option;
}

}

int play_length_meters(const std::vector<hole_data>& holes, const float meters_per_world_unit) {
    float length = 0.0f;
    for (const hole_data& hole : holes) {
        length += polyline_length(line_of_play(hole)) * meters_per_world_unit;
    }
    return static_cast<int>(std::lround(length));
}

startup_catalog_result load_startup_catalog(const game_content& content, const text_assets& text) {
    startup_catalog catalog;
    std::string error;
    for (const course_definition& course : content.courses) {
        std::optional<startup_course_option> option =
            make_course_option(content.asset_root, course, content.tuning.scale.meters_per_world_unit, error);
        if (!option) {
            return {std::nullopt, error};
        }
        catalog.courses.push_back(std::move(*option));
    }
    catalog.name_chars = font_charset(text.font);
    catalog.name_max_length = static_cast<std::size_t>(content.tuning.server.name_max_length);
    catalog.settings = content.settings;
    for (const char* key : {text_menu_main_link_login, text_menu_main_sign_out, "menu.settings.account.sign_in"}) {
        catalog.account_labels.emplace(key, lookup_text(text, key));
    }
    for (const setting_definition& definition : content.settings) {
        catalog.setting_labels.push_back(lookup_text(text, definition.label_key.c_str()));
    }
    for (const char* name : {"menu_settings", "menu_controls", "menu_licences"}) {
        const auto source = read_text_file(content.asset_root + "/interface/icons/pixel/" + name + ".json");
        const auto icon = source ? parse_pixel_icon_from_text(*source) : std::nullopt;
        if (!icon) { return {std::nullopt, std::string("cannot read menu icon: ") + name}; }
        catalog.menu_icons.push_back(*icon);
    }
    const auto source = read_text_file(content.asset_root + "/interface/licences.json");
    const auto root = source ? parse_json(*source) : std::nullopt;
    const json* pages = root ? json_array(*root, "pages") : nullptr;
    if (!pages || pages->empty()) { return {std::nullopt, "missing licence pages"}; }
    for (const json& page : *pages) {
        if (!page.is_string() || page.get<std::string>().empty()) { return {std::nullopt, "invalid licence page"}; }
        catalog.licence_pages.push_back(lookup_text(text, page.get<std::string>().c_str()));
    }
    return {std::move(catalog), {}};
}

