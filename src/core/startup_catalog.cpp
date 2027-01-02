#include "core/startup_flow.h"
#include "game/content_files.h"
#include "game/course_world_loader.h"
#include "physics/parallel.h"
#include "game/json_util.h"
#include "game/play_area.h"
#include "game/pixel_font_data.h"
#include "game/hole_sign.h"
#include "game/text_ids.h"
#include <array>
#include <cmath>
#include <utility>

namespace {
// The placed holes' fairways, greens, bunkers and water; the rough is left out.
render_course_preview make_course_preview(const std::vector<hole_data>& placed) {
    render_course_preview map;
    for (const bool fairways : {true, false}) {
        for (const hole_data& hole : placed) {
            for (const material_zone& zone : hole.material_zones) {
                const bool shown = zone.type == material_zone_type::fairway || zone.type == material_zone_type::green ||
                                   zone.type == material_zone_type::bunker || zone.type == material_zone_type::water;
                if (!shown || (zone.type == material_zone_type::fairway) != fairways) {
                    continue;
                }
                for (const std::array<glm::vec2, 3>& corners : zone_triangles(zone)) {
                    map.patches.push_back(render_course_preview::patch{zone.type, corners});
                }
            }
        }
    }
    for (const hole_data& hole : placed) {
        if (ribbon_paints_fairway(hole) && hole.spline.control_points.size() >= 2) {
            map.fairways.push_back(render_course_preview::ribbon{hole.spline.control_points, hole.spline.width});
        }
        map.pins.push_back(hole.pin_position);
        map.tees.push_back(hole.tee_position);
    }
    map.outline = placed_holes_outline(placed);
    return map;
}

std::optional<startup_course_option> make_course_option(const std::string& asset_root, const course_definition& course,
                                                        const std::optional<std::string>& dependency,
                                                        const float meters_per_world_unit, std::string& error) {
    startup_course_option option;
    option.course = course;
    const auto loaded = load_course_outline(asset_root, course, dependency);
    if (!loaded.value) {
        error = "course " + course.id + ": " + loaded.error;
        return std::nullopt;
    }
    const auto& holes = loaded.value->holes;
    for (const auto& hole : holes) option.total_par += hole.par;
    option.length_meters = play_length_meters(holes, meters_per_world_unit);
    std::vector<hole_data> placed;
    for (std::size_t i = 0; i < holes.size(); ++i)
        placed.push_back(place_hole(holes[i], loaded.value->hole_starts[i]));
    option.map = make_course_preview(placed);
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
    const std::optional<std::string> dependency = load_simulation_dependency(content.asset_root);
    std::vector<std::optional<startup_course_option>> options(content.courses.size());
    std::vector<std::string> errors(options.size());
    parallel_for(options.size(), 1, [&](const std::size_t i) {
        options[i] = make_course_option(content.asset_root, content.courses[i], dependency,
                                        content.tuning.scale.meters_per_world_unit, errors[i]);
    });
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (!options[i]) {
            return {std::nullopt, errors[i]};
        }
        catalog.courses.push_back(std::move(*options[i]));
    }
    catalog.name_chars = font_charset(text.font);
    catalog.name_max_length = static_cast<std::size_t>(content.tuning.server.name_max_length);
    catalog.settings = content.settings;
    for (const char* key : {text_menu_main_link_login, text_menu_main_support_code, text_menu_privacy, text_menu_main_sign_out,
                            "menu.settings.account.sign_in"}) {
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

