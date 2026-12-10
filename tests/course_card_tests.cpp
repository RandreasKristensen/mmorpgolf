#include "doctest.h"

#include "core/startup_flow.h"
#include "game/condition_icons.h"
#include "game/content_files.h"
#include "game/course_world_loader.h"
#include "renderer/menu_card.h"

#include "test_support.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

TEST_CASE("a course card's icons: the part of the day, the weather by the sun, a windsock stripe per 3 knots") {
    CHECK(part_of_day_icon("hub.part.sunrise") == "time_sunrise");
    CHECK(weather_icon(weather_kind::rain, true) == "weather_rain");
    CHECK(weather_icon(weather_kind::clear, true) == "weather_clear");
    // No sun: the moon for a clear sky, and no rainbow in a shower.
    CHECK(weather_icon(weather_kind::clear, false) == "weather_clear_night");
    CHECK(weather_icon(weather_kind::sun_shower, false) == "weather_light_rain");
    CHECK(weather_icon(weather_kind::fog, false) == "weather_fog");
    CHECK(windsock_stripes(0.0f) == 0);
    CHECK(windsock_stripes(1.5f) == 0);   // 2.9 knots
    CHECK(windsock_stripes(1.6f) == 1);   // 3.1 knots
    CHECK(windsock_stripes(7.0f) == 4);   // 13.6 knots
    CHECK(windsock_stripes(7.8f) == 5);   // 15.2 knots: straight out
    CHECK(windsock_stripes(30.0f) == 5);
    CHECK(wind_icon(4.0f) == "wind_2");
    for (const std::string& id : condition_icon_ids()) {
        CHECK(find_pixel_icon(shipped_content().icons, id) != nullptr);
    }
}

TEST_CASE("a course card's map keeps the course's handedness and holds every hole") {
    // From a shared tee, one hole east (+X), one north (-Z).
    render_course_preview map;
    map.tees = {glm::vec3(0.0f), glm::vec3(0.0f)};
    map.pins = {glm::vec3(300.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -150.0f)};
    map.outline = {glm::vec3(0.0f), map.pins[0], map.pins[1]};
    const ui_rect box{glm::vec2(-0.6f, 0.3f), glm::vec2(0.12f, 0.08f)};
    for (const overlay_grid grid : {overlay_grid{640, 360}, overlay_grid{480, 360}}) {
        const course_map_layout layout = course_card_map_layout(map, box, grid);
        const glm::vec2 tee = map_point(layout, map.tees[0]);
        const glm::vec2 east = map_point(layout, map.pins[0]) - tee;
        const glm::vec2 north = map_point(layout, map.pins[1]) - tee;
        for (const glm::vec3& point : {map.tees[0], map.pins[0], map.pins[1]}) {
            const glm::vec2 at = map_point(layout, point);
            CHECK(rect_contains(inset_rect(box, glm::vec2(-1.0e-4f)), at));
        }
        // Turned, never mirrored: north is a quarter turn anticlockwise
        // from east on the screen as seen from above the course.
        const glm::vec2 pixels = pixels_per_clip(grid);
        const glm::vec2 east_px = east * pixels;
        const glm::vec2 north_px = north * pixels;
        CHECK(east_px.x * north_px.y - east_px.y * north_px.x > 0.0f);
        // The longer hole fills the box's width, not its height.
        CHECK(glm::length(east_px) > glm::length(north_px));
    }
}

TEST_CASE("every shipped course's card map is drawn inside its frame, whatever lies round the course") {
    const startup_catalog catalog = *load_startup_catalog(shipped_content(), shipped_text_assets()).catalog;
    const ui_rect inner{glm::vec2(0.1f, 0.3f), glm::vec2(0.66f, 0.1f)};
    const ui_rect box = course_card_map_box(inner);
    // The frame's line lies across the box's edge.
    const ui_rect frame = inset_rect(box, glm::vec2(-0.005f));
    for (const overlay_grid grid : {overlay_grid{640, 360}, overlay_grid{480, 360}, overlay_grid{842, 360}}) {
        for (const startup_course_option& option : catalog.courses) {
            render_startup_tile tile;
            tile.course_map = option.map;
            overlay_batch batch;
            batch.grid = grid;
            draw_course_card(batch, shipped_text_assets(), tile, inner, test_scene_colors().ground);
            REQUIRE(!batch.vertices.empty());
            std::size_t outside = 0;
            for (const overlay_vertex& vertex : batch.vertices) {
                outside += rect_contains(frame, vertex.position) ? 0U : 1U;
            }
            CHECK(outside == 0U);
        }
    }
}

TEST_CASE("a course card's line two: each badge's icon, then its words, then the remarks, left to right inside it") {
    render_startup_tile tile;
    tile.subtitle = "MIDSUMMER";
    tile.badges = {render_tile_badge{*find_pixel_icon(shipped_content().icons, "time_sunrise"), "6:12 AM SUNRISE"},
                   render_tile_badge{*find_pixel_icon(shipped_content().icons, "weather_rain"), "RAIN"},
                   render_tile_badge{*find_pixel_icon(shipped_content().icons, "wind_2"), "4 M/S"}};
    const ui_rect line{glm::vec2(0.1f, 0.2f), glm::vec2(0.6f, 0.05f)};
    const overlay_grid grid{640, 360};
    const course_card_line laid = lay_out_course_card_line(shipped_text_assets(), tile, line, grid);
    REQUIRE(laid.icons.size() == 3U);
    REQUIRE(laid.labels.size() == 3U);
    float left = rect_left(line);
    for (std::size_t i = 0; i < 3U; ++i) {
        CHECK(rect_left(laid.icons[i]) >= left - 1.0e-5f);
        CHECK(rect_left(laid.labels[i]) > rect_right(laid.icons[i]) - 1.0e-5f);
        CHECK(rect_right(laid.labels[i]) > rect_left(laid.labels[i]));
        CHECK(rect_top(laid.icons[i]) <= rect_top(line) + 1.0e-5f);
        CHECK(rect_bottom(laid.icons[i]) >= rect_bottom(line) - 1.0e-5f);
        left = rect_right(laid.labels[i]);
    }
    CHECK(rect_left(laid.rest) > left);
    CHECK(near(rect_right(laid.rest), rect_right(line)));
}

TEST_CASE("a world's hole starts read alone are the ones its whole world reads") {
    for (const course_definition& course : fixture_content().courses) {
        const std::optional<std::string> text = read_text_file(course_world_file_path(fixture_root(), course));
        REQUIRE(text);
        const parsed<course_world_definition> whole = parse_course_world_from_text(*text, course);
        const parsed<std::vector<course_world_hole_start>> alone = parse_hole_starts_from_text(*text, course);
        REQUIRE(whole.value);
        REQUIRE(alone.value);
        REQUIRE(alone.value->size() == whole.value->hole_starts.size());
        for (std::size_t i = 0; i < alone.value->size(); ++i) {
            CHECK((*alone.value)[i].position == whole.value->hole_starts[i].position);
            CHECK((*alone.value)[i].rotation_degrees == whole.value->hole_starts[i].rotation_degrees);
        }
    }
    const course_definition three = course_of({"a.json", "b.json", "c.json"});
    const std::string world = R"({"id": "w", "kind": "hole_starts", "note": "[\"hole_starts\" ]", "hole_starts": [
        {"hole_index": 1, "position": [5, 0, 0]}, {"hole_index": 0, "position": [1, 0, 0], "id": "a]b"},
        {"hole_index": 2, "position": [9, 0, 0]}], "ground": {"heights": [1, 2]}})";
    const auto starts = parse_hole_starts_from_text(world, three);
    REQUIRE(starts.value);
    CHECK((*starts.value)[0].position.x == 1.0f);
    CHECK((*starts.value)[2].position.x == 9.0f);
    CHECK(!parse_hole_starts_from_text(R"({"hole_starts": [{"hole_index": 0, "position": [1, 0, 0]}]})", three).value);
}
