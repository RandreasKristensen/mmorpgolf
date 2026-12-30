#include "doctest.h"

#include "core/controls_screen.h"
#include "core/startup_flow.h"
#include "game/content_files.h"
#include "game/text_ids.h"
#include "game/text_assets.h"
#include "renderer/menu_overlay.h"

#include "test_support.h"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

namespace {
bool has_sound(const std::vector<ui_sound>& sounds, const ui_sound sound) {
    return std::find(sounds.begin(), sounds.end(), sound) != sounds.end();
}

startup_catalog two_courses() {
    course_definition first;
    first.id = "first";
    first.name = "First";
    course_definition second;
    second.id = "second";
    second.name = "Second";
    startup_catalog catalog;
    catalog.courses = {startup_course_option{first, 0, {}}, startup_course_option{second, 0, {}}};
    return catalog;
}
}

TEST_CASE("main words and icons open only the requested flows, regardless of login") {
    const startup_catalog catalog = two_courses();
    input_state enter; enter.enter.pressed = true;
    for (const bool logged_in : {false, true}) {
        online_menu_status online;
        if (logged_in) { online.status = net_status::connected; online.account_id = 7; online.name = "ANNA"; }
        for (int choice = 0; choice < 6; ++choice) {
            startup_flow_state state; state.selection = choice;
            const auto result = update_startup_menu(state, enter, {}, catalog, online);
            if (choice == 0) { CHECK(result.action == startup_action::start_course); CHECK(result.play == play_mode::offline); }
            if (choice == 1) { CHECK(state.flow == (logged_in ? startup_flow::joining : startup_flow::online_login)); }
            if (choice == 2) { CHECK(result.action == startup_action::quit); }
            if (choice == 3) { CHECK(state.flow == startup_flow::settings); }
            if (choice == 4) { CHECK(state.flow == startup_flow::help); }
            if (choice == 5) { CHECK(state.flow == startup_flow::licences); }
        }
        startup_flow_state state;
        const auto menu = make_startup_menu_render_data(state, catalog, shipped_text_assets(), online);
        REQUIRE(menu.tiles.size() == 6U);
        CHECK(menu.tiles[0].title == "PLAY"); CHECK(menu.tiles[1].title == "PLAY ONLINE");
        CHECK(menu.tiles[2].title == "QUIT"); CHECK(menu.tiles[3].title == "SETTINGS");
        CHECK(menu.tiles[4].title == "CONTROLS"); CHECK(menu.tiles[5].title == "LICENCES");
        CHECK(menu.subtitle.empty());
    }
}

TEST_CASE("Escape leaves submenus one step and never asks a question at main") {
    startup_flow_state state; state.flow = startup_flow::help;
    input_state escape; escape.escape.pressed = true;
    update_startup_menu(state, escape, {}, two_courses());
    CHECK(state.flow == startup_flow::main);
    const auto result = update_startup_menu(state, escape, {}, two_courses());
    CHECK(state.flow == startup_flow::main); CHECK(result.action == startup_action::none);
}

TEST_CASE("pause opens on RESUME and HOME, MAIN MENU and QUIT act without confirmation") {
    input_state enter, escape;
    enter.enter.pressed = true; escape.escape.pressed = true;
    for (int choice = 0; choice < 5; ++choice) {
        startup_flow_state state; enter_playing(state); open_pause_menu(state);
        CHECK(state.pause_selection == 0);
        const auto menu = make_pause_menu_render_data(state, shipped_text_assets(), {});
        CHECK(menu.title.empty()); REQUIRE(menu.tiles.size() == 7U); CHECK(menu.tiles[0].selected);
        CHECK(menu.tiles[2].title == "MAIN MENU"); CHECK(menu.tiles[4].title == "BALL RELIEF");
        CHECK(menu.tiles[6].title == "CONTROLS");
        for (int tile = 0; tile < 7; ++tile) {
            CHECK(startup_tile_at(menu.screen, 7, startup_tile_center(menu.screen, tile, 7)) == tile);
        }
        state.pause_selection = choice;
        const auto result = update_pause_menu(state, enter, {}, {});
        CHECK(!state.pause_active); CHECK(result.home == (choice == 1)); CHECK(result.main_menu == (choice == 2));
        CHECK(result.quit == (choice == 3)); CHECK(result.relief == (choice == 4));
    }
    startup_flow_state state; open_pause_menu(state);
    const auto result = update_pause_menu(state, escape, {}, {});
    CHECK(!state.pause_active); CHECK(!result.home); CHECK(!result.quit); CHECK(!result.main_menu);
    CHECK(has_sound(result.sounds, ui_sound::back));
}

TEST_CASE("the controls screen opens on the way last played, Q/E and a click change its tab, from every menu") {
    controls_played played;
    input_state keys;
    note_controls_played(played, input_device::keyboard, keys);
    CHECK(played.last == controls_scheme::mouse);
    keys.touchpad_travel = glm::vec2(0.0f, 0.4f);
    note_controls_played(played, input_device::keyboard, keys);
    CHECK(played.last == controls_scheme::touchpad);
    note_controls_played(played, input_device::pad, {});
    CHECK(played.last == controls_scheme::controller);
    // Back on the keyboard, the pointer last told until the mouse's own wheel turns.
    note_controls_played(played, input_device::keyboard, {});
    CHECK(played.last == controls_scheme::touchpad);
    input_state wheel;
    wheel.wheel_steps = 1;
    note_controls_played(played, input_device::keyboard, wheel);
    CHECK(played.last == controls_scheme::mouse);

    input_state enter, escape, next, back;
    enter.enter.pressed = true; escape.escape.pressed = true; next.key_e.pressed = true; back.key_q.pressed = true;
    startup_flow_state state;
    state.played.last = controls_scheme::controller;
    state.selection = static_cast<int>(main_menu_item::help);
    update_startup_menu(state, enter, {}, two_courses());
    REQUIRE(state.flow == startup_flow::help);
    CHECK(state.controls_tab == controls_scheme::controller);
    const auto menu = make_startup_menu_render_data(state, two_courses(), shipped_text_assets());
    CHECK(menu.screen == startup_menu_screen::help);
    REQUIRE(menu.tabs.size() == 3U);
    CHECK(menu.selected_tab == 2);
    const auto result = update_startup_menu(state, next, {}, two_courses());
    CHECK(state.controls_tab == controls_scheme::mouse);
    CHECK(has_sound(result.sounds, ui_sound::move));
    update_startup_menu(state, back, {}, two_courses());
    CHECK(state.controls_tab == controls_scheme::controller);
    update_startup_menu(state, {}, menu_pointer{std::nullopt, startup_tab_box(1, 3).center}, two_courses());
    CHECK(state.controls_tab == controls_scheme::touchpad);
    // Back to the main menu, the way last played is kept.
    update_startup_menu(state, escape, {}, two_courses());
    CHECK(state.flow == startup_flow::main);
    CHECK(state.played.last == controls_scheme::controller);

    // In a round: the pause menu's CONTROLS, and Escape back to the pause menu.
    startup_flow_state paused;
    enter_playing(paused); open_pause_menu(paused);
    paused.played.last = controls_scheme::touchpad;
    paused.pause_selection = 6;
    update_pause_menu(paused, enter, {}, {});
    CHECK(paused.pause_active);
    CHECK(paused.pause_controls);
    CHECK(paused.controls_tab == controls_scheme::touchpad);
    CHECK(make_pause_menu_render_data(paused, shipped_text_assets(), {}).screen == startup_menu_screen::help);
    update_pause_menu(paused, next, {}, {});
    CHECK(paused.controls_tab == controls_scheme::controller);
    update_pause_menu(paused, escape, {}, {});
    CHECK(paused.pause_active);
    CHECK(!paused.pause_controls);
    CHECK(make_pause_menu_render_data(paused, shipped_text_assets(), {}).screen == startup_menu_screen::pause);
}

TEST_CASE("word and icon hit boxes select the visible menu item") {
    for (int i = 0; i < 6; ++i) {
        startup_flow_state state;
        const auto center = startup_tile_center(startup_menu_screen::main, i, 6);
        CHECK(startup_tile_at(startup_menu_screen::main, 6, center) == i);
        update_startup_menu(state, {}, menu_pointer{std::nullopt, center}, two_courses());
        if (i == 4) { CHECK(state.flow == startup_flow::help); }
    }
}

TEST_CASE("the natural shot picker opens on straight, starts its course with the shape picked, and Escape goes back") {
    const startup_catalog catalog = two_courses();
    startup_flow_state state;
    open_natural_shape_picker(state, catalog.courses[1].course, play_mode::offline);
    REQUIRE(state.flow == startup_flow::natural_shape_picker);
    const render_startup_menu picker = make_startup_menu_render_data(state, catalog, shipped_text_assets());
    REQUIRE(picker.tiles.size() == 3U);
    CHECK(picker.tiles[1].selected);

    input_state down;
    down.down.pressed = true;
    update_startup_menu(state, down, menu_pointer{}, catalog);
    input_state accept;
    accept.enter.pressed = true;
    const startup_menu_result result = update_startup_menu(state, accept, menu_pointer{}, catalog);
    CHECK(result.action == startup_action::start_course);
    CHECK(result.course.id == catalog.courses[1].course.id);
    REQUIRE(result.natural.has_value());
    CHECK(*result.natural == natural_shape::fade);

    input_state escape;
    escape.escape.pressed = true;
    open_natural_shape_picker(state, catalog.courses[0].course, play_mode::offline);
    const startup_menu_result back = update_startup_menu(state, escape, menu_pointer{}, catalog);
    CHECK(back.action == startup_action::none);
    CHECK(!back.natural);
    CHECK(state.flow == startup_flow::main);
}


TEST_CASE("the catalog totals each course's par and maps every hole where the course places it") {
    const startup_catalog catalog = *load_startup_catalog(*load_game_content(MMORPGOLF_ASSETS_DIR).content, shipped_text_assets()).catalog;
    REQUIRE(!catalog.courses.empty());
    CHECK(catalog.name_max_length > 0U);
    CHECK(catalog.name_chars.find('A') != std::string::npos);
    for (const startup_course_option& option : catalog.courses) {
        CHECK(option.total_par >= static_cast<int>(option.course.holes.size()) * 3);
        CHECK(option.map.tees.size() == option.course.holes.size());
        CHECK(option.map.pins.size() == option.course.holes.size());
        CHECK(option.map.outline.size() >= 3U);
        CHECK(!option.map.patches.empty());
    }
}

TEST_CASE("a course's length is its holes' play lengths, tee to green along each line of play, not the walk between them") {
    hole_data bent;
    bent.tee_position = glm::vec3(0.0f, 0.0f, 0.0f);
    bent.pin_position = glm::vec3(30.0f, 5.0f, 100.0f);
    // The ends repeat the tee and the green; only the corner between them bends the line.
    bent.spline.control_points = {bent.tee_position, glm::vec3(30.0f, 0.0f, 40.0f), bent.pin_position};
    hole_data straight;
    straight.tee_position = glm::vec3(300.0f, 0.0f, 0.0f);
    straight.pin_position = glm::vec3(300.0f, 0.0f, 200.0f);
    straight.spline.control_points = {straight.tee_position, straight.pin_position};
    // 50 m to the corner and 60 m on, plus 200 m, wherever the holes lie: 310 m.
    CHECK(play_length_meters({bent, straight}, 1.0f) == 310);
    CHECK(play_length_meters({bent, straight}, 0.5f) == 155);
    CHECK(play_length_meters({}, 1.0f) == 0);
}

TEST_CASE("every shipped course has a length: at least its holes' straight lines, and a golf course's size") {
    const game_content content = *load_game_content(MMORPGOLF_ASSETS_DIR).content;
    const startup_catalog catalog = *load_startup_catalog(content, shipped_text_assets()).catalog;
    REQUIRE(catalog.courses.size() == content.courses.size());
    for (const startup_course_option& option : catalog.courses) {
        float straight = 0.0f;
        for (std::size_t i = 0; i < option.course.holes.size(); ++i) {
            const std::optional<hole_data> hole = load_hole_from_file(course_hole_path(content.asset_root, option.course, i));
            REQUIRE(hole.has_value());
            straight += horizontal_distance(hole->tee_position, hole->pin_position) * content.tuning.scale.meters_per_world_unit;
        }
        CHECK(static_cast<float>(option.length_meters) >= straight - 1.0f);
        CHECK(option.length_meters > static_cast<int>(option.course.holes.size()) * 50);
        CHECK(option.length_meters < static_cast<int>(option.course.holes.size()) * 700);
    }
}
