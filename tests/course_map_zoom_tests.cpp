#include "doctest.h"

#include "core/key_bindings.h"
#include "core/touchpad_drag.h"
#include "game/course_map_view.h"
#include "renderer/course_map_layout.h"
#include "renderer/course_map_overlay.h"

#include "test_support.h"

#include <cmath>
#include <vector>

#include <glm/geometric.hpp>

namespace {
const setup_tuning& setup() {
    return shipped_content().tuning.setup;
}

std::vector<glm::vec3> box_outline(const glm::vec3& low, const glm::vec3& high) {
    return {low, glm::vec3(high.x, 0.0f, low.z), high, glm::vec3(low.x, 0.0f, high.z)};
}
}

TEST_CASE("zooming the course map keeps the point under the cursor where it is") {
    render_data data;
    data.course_map_outline = box_outline(glm::vec3(0.0f), glm::vec3(900.0f, 0.0f, 500.0f));
    const overlay_grid grid{640, 360};
    const course_map_layout whole = make_course_map_layout(data, grid);
    const glm::vec2 pointer(0.4f, -0.3f);
    const glm::vec2 cursor = whole.center + pointer * whole.half_size;
    const glm::vec3 under = map_world_point(whole, cursor);

    course_map_view view;
    for (int i = 0; i < 4; ++i) {
        view = zoomed_course_map(view, course_map_zoom_factor(1, 0.0f, setup()), pointer, setup());
        data.course_map_zoom = view.zoom;
        data.course_map_focus = view.focus;
        const course_map_layout zoomed = make_course_map_layout(data, grid);
        CHECK(glm::length(map_point(zoomed, under) - cursor) < 0.0001f);
        // The paper stays; the course on it grows.
        CHECK(zoomed.half_size == whole.half_size);
        CHECK(std::abs(zoomed.scale.y - whole.scale.y * view.zoom) < 1.0e-6f);
    }
    CHECK(std::abs(view.zoom - std::pow(setup().map_zoom_per_notch, 4.0f)) < 0.0001f);
}

TEST_CASE("the course map zooms out no further than the whole course, in no further than the most, never past the paper") {
    course_map_view view = zoomed_course_map({}, 0.5f, glm::vec2(0.9f), setup());
    CHECK(view.zoom == 1.0f);
    CHECK(view.focus == glm::vec2(0.0f));
    view = zoomed_course_map(view, 1000.0f, glm::vec2(1.0f, -1.0f), setup());
    CHECK(view.zoom == setup().map_zoom_most);
    // Zoomed at the paper's corner, the view's edge is the paper's.
    const course_map_window window = zoomed_sheet_window(view.zoom, view.focus);
    CHECK(std::abs(window.high.x - 1.0f) < 0.0001f);
    CHECK(std::abs(window.low.y) < 0.0001f);
    // Zoomed back out, the whole paper again.
    view = zoomed_course_map(view, 0.001f, glm::vec2(0.0f), setup());
    CHECK(view.zoom == 1.0f);
    CHECK(glm::length(view.focus) < 0.0001f);
}

TEST_CASE("with the map open the wheel and two fingers zoom it, and change no club, setup or bag") {
    input_state keys;
    keys.wheel_steps = 2;
    const game_input wheel = game_input_from_keys(keys, 0.0f, setup(), false, true);
    CHECK(wheel.map_zoom_notches == 2);
    CHECK(wheel.carried_steps == 0);
    CHECK(wheel.backswing_steps == 0);
    CHECK(wheel.bag_steps == 0);
    CHECK(game_input_from_keys(keys, 0.0f, setup(), false, false).map_zoom_notches == 0);

    // Fingers pushed away (towards negative travel) zoom in, and move no cursor nor hold the right button.
    input_state fingers;
    fingers.touchpad_travel = glm::vec2(0.0f, -1.5f);
    fingers.wheel_steps = 1;
    touchpad_drag drag;
    const input_state on_map = with_touchpad_drag(fingers, drag, setup(), touchpad_use::map, 0.016f);
    CHECK(!on_map.mouse_right.is_down);
    CHECK(on_map.mouse_dx == 0.0f);
    CHECK(on_map.mouse_dy == 0.0f);
    const game_input zoom = game_input_from_keys(on_map, 0.0f, setup(), false, true);
    CHECK(zoom.map_zoom_notches == 0);
    CHECK(zoom.map_zoom_travel > 0.0f);
    CHECK(course_map_zoom_factor(zoom.map_zoom_notches, zoom.map_zoom_travel, setup()) > 1.0f);
}

TEST_CASE("the cursor is on the map's paper where the paper is drawn, and off it beyond") {
    const std::vector<glm::vec3> outline = box_outline(glm::vec3(0.0f), glm::vec3(900.0f, 0.0f, 500.0f));
    const overlay_grid grid{640, 360};
    render_data data;
    data.course_map_outline = outline;
    const course_map_layout layout = make_course_map_layout(data, grid);
    const auto at = course_map_paper_point(outline, layout.center + glm::vec2(0.5f, -0.25f) * layout.half_size, grid);
    REQUIRE(at);
    CHECK(glm::length(*at - glm::vec2(0.5f, -0.25f)) < 0.0001f);
    CHECK(!course_map_paper_point(outline, layout.center + glm::vec2(1.2f, 0.0f) * layout.half_size, grid));
}

TEST_CASE("zoomed in, the course follows a drag under the cursor and stops at the paper's edge") {
    render_data data;
    data.course_map_outline = box_outline(glm::vec3(0.0f), glm::vec3(900.0f, 0.0f, 500.0f));
    const overlay_grid grid{640, 360};
    course_map_view view = zoomed_course_map({}, 3.0f, glm::vec2(0.0f), setup());
    data.course_map_zoom = view.zoom;
    data.course_map_focus = view.focus;
    const course_map_layout before = make_course_map_layout(data, grid);
    const glm::vec2 cursor = before.center;
    const glm::vec3 held = map_world_point(before, cursor);
    const glm::vec2 travel(0.1f, -0.07f);
    view = panned_course_map(view, course_map_paper_travel(data.course_map_outline, travel, grid));
    data.course_map_focus = view.focus;
    CHECK(glm::length(map_point(make_course_map_layout(data, grid), held) - (cursor + travel)) < 0.0001f);
    view = panned_course_map(view, glm::vec2(100.0f, 100.0f));
    CHECK(zoomed_sheet_window(view.zoom, view.focus).low == glm::vec2(0.0f));
    // The whole paper has nowhere to go.
    CHECK(panned_course_map({}, glm::vec2(0.5f)).focus == glm::vec2(0.0f));
}

TEST_CASE("over the zoomed map the left button, two fingers and the arrows move it and nothing else") {
    input_state keys;
    keys.mouse_left.is_down = keys.mouse_left.pressed = true;
    keys.mouse_dx = 12.0f;
    keys.mouse_dy = -5.0f;
    keys.right.is_down = keys.right.pressed = keys.up.is_down = true;
    CHECK(map_drag_pixels(keys) == glm::vec2(12.0f, -5.0f));
    const game_input arrows = game_input_from_keys(keys, 0.0f, setup(), false, true);
    CHECK(arrows.map_slide == glm::ivec2(1, 1));
    CHECK(arrows.pull_x == 0.0f);
    CHECK(!arrows.turn_right_held);
    CHECK(!arrows.look_up_held);
    CHECK(!arrows.take_club);

    // Two fingers drag the zoomed map; with Ctrl, or begun on the whole one, they zoom.
    input_state fingers;
    fingers.touchpad_travel = glm::vec2(1.0f, 2.0f);
    touchpad_drag drag;
    const input_state dragged = with_touchpad_drag(fingers, drag, setup(), touchpad_use::map_zoomed, 0.016f);
    CHECK(map_drag_pixels(dragged) == touchpad_counts(fingers.touchpad_travel, setup()));
    CHECK(game_input_from_keys(dragged, 0.0f, setup(), false, true).map_zoom_travel == 0.0f);
    drag = {};
    fingers.ctrl.is_down = true;
    CHECK(with_touchpad_drag(fingers, drag, setup(), touchpad_use::map_zoomed, 0.016f).touchpad_travel == fingers.touchpad_travel);
    drag = {};
    fingers.ctrl.is_down = false;
    with_touchpad_drag(fingers, drag, setup(), touchpad_use::map, 0.016f);
    const input_state still_zooming = with_touchpad_drag(fingers, drag, setup(), touchpad_use::map_zoomed, 0.016f);
    CHECK(still_zooming.map_drag == glm::vec2(0.0f));
    CHECK(still_zooming.touchpad_travel == fingers.touchpad_travel);
}
