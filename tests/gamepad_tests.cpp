#include "doctest.h"

#include "core/gamepad.h"
#include "core/key_bindings.h"
#include "core/touchpad_drag.h"
#include "game/content_files.h"
#include "game/game_state.h"
#include "test_support.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <optional>
#include <string>

namespace {
gamepad_tuning test_pad() {
    gamepad_tuning tuning;
    tuning.stick_dead_zone = 0.1f;
    tuning.stick_press = 0.5f;
    tuning.stick_release = 0.3f;
    tuning.run_tilt = 0.9f;
    tuning.trigger_press = 0.4f;
    tuning.trigger_release = 0.2f;
    tuning.look_counts_per_second = 1000.0f;
    tuning.look_curve_power = 1.0f;
    tuning.pull_counts_per_second = 100.0f;
    tuning.flick_swipes = 1.2f;
    tuning.cursor_heights_per_second = 1.0f;
    tuning.touchpad_split = 0.5f;
    return tuning;
}
const gamepad_tuning pad_tuning = test_pad();

setup_tuning test_setup() {
    setup_tuning setup;
    setup.drag_threshold_counts = 6;
    setup.pull_counts_per_step = 10;
    setup.swipe_drag_counts = 100;
    setup.swipe_wheel_amount = 3.0f;
    setup.touchpad_grace_seconds = 0.25f;
    setup.touchpad_cursor_grace_seconds = 1.0f;
    setup.touchpad_axis_lock_amount = 0.3f;
    return setup;
}
const setup_tuning setup = test_setup();

constexpr float dt = 1.0f / 60.0f;

pad_place at(const pad_layout layout, const bool cursor_shown = false) { return pad_place{layout, cursor_shown}; }

gamepad_state connected() {
    gamepad_state pad;
    pad.connected = true;
    return pad;
}

gamepad_state holding(const pad_button button) {
    gamepad_state pad = connected();
    pad.held[static_cast<std::size_t>(button)] = true;
    return pad;
}

input_state frame_of(const gamepad_state& pad, gamepad_memory& memory, const pad_place& place, const input_state& keys = {}) {
    return with_gamepad(keys, pad, memory, place, pad_tuning, setup, dt).input;
}

input_state pressed_once(const pad_button button, const pad_place& place) {
    gamepad_memory memory;
    return frame_of(holding(button), memory, place);
}
}

TEST_CASE("controller on foot: cross jumps, square interacts, circle and options cancel, L2 raises the rangefinder") {
    const pad_place foot = at(pad_layout::on_foot);
    const game_input cross = game_input_from_keys(pressed_once(pad_button::cross, foot), 0.0f, setup);
    CHECK(cross.jump);
    CHECK(cross.swing);
    CHECK(game_input_from_keys(pressed_once(pad_button::square, foot), 0.0f, setup).interact);
    CHECK(game_input_from_keys(pressed_once(pad_button::circle, foot), 0.0f, setup).cancel);
    CHECK(game_input_from_keys(pressed_once(pad_button::options, foot), 0.0f, setup).cancel);
    CHECK(game_input_from_keys(pressed_once(pad_button::create, foot), 0.0f, setup).toggle_course_map);
    CHECK(game_input_from_keys(pressed_once(pad_button::r1, foot), 0.0f, setup).carried_steps == 1);
    CHECK(game_input_from_keys(pressed_once(pad_button::l1, foot), 0.0f, setup).watch_held);
    CHECK(game_input_from_keys(pressed_once(pad_button::l3, foot), 0.0f, setup).crouch_held);
    CHECK(game_input_from_keys(pressed_once(pad_button::r3, foot), 0.0f, setup).toggle_pacing);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_up, foot), 0.0f, setup).move_bag);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_down, foot), 0.0f, setup).drop_practice_ball);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_left, foot), 0.0f, setup).use_smokable);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_right, foot), 0.0f, setup).use_drinkable);
    CHECK(pressed_once(pad_button::triangle, foot).key_v.pressed);

    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.left_trigger = 1.0f;
    const game_input aiming = game_input_from_keys(frame_of(pad, memory, foot), 0.0f, setup);
    CHECK(aiming.rangefinder_held);
    CHECK(aiming.pull_x == 0.0f);
}

TEST_CASE("controller over the ball: L3 resets, R3 snaps the view, the D-pad pulls face and ball, L2 is the left button") {
    const pad_place address = at(pad_layout::address);
    CHECK(game_input_from_keys(pressed_once(pad_button::l3, address), 0.0f, setup).reset_setup);
    CHECK(game_input_from_keys(pressed_once(pad_button::r3, address), 0.0f, setup).snap_view);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_up, address), 0.0f, setup).look_up_held);
    CHECK(game_input_from_keys(pressed_once(pad_button::dpad_left, address), 0.0f, setup).turn_left_held);

    // L2 held, the right stick pulls at its own slower rate instead of looking.
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.left_trigger = 1.0f;
    pad.right_stick = glm::vec2(1.0f, 0.0f);
    const game_input pulled = game_input_from_keys(frame_of(pad, memory, address), 0.01f, setup);
    CHECK(near(pulled.pull_x, pad_tuning.pull_counts_per_second * dt, 0.001f));
    CHECK(pulled.look_yaw == 0.0f);
}

TEST_CASE("a held button keeps the key it pressed until let go, wherever I am by then") {
    gamepad_memory memory;
    const gamepad_state l3 = holding(pad_button::l3);
    CHECK(frame_of(l3, memory, at(pad_layout::on_foot)).key_c.pressed);
    // Stepped up to the ball with it held: still C, and no X pressed.
    const input_state over_ball = frame_of(l3, memory, at(pad_layout::address));
    CHECK(over_ball.key_c.is_down);
    CHECK(!over_ball.key_x.is_down);
    CHECK(!over_ball.key_x.pressed);
    const input_state let_go = frame_of(connected(), memory, at(pad_layout::address));
    CHECK(let_go.key_c.released);
    CHECK(!let_go.key_c.is_down);
    CHECK(frame_of(l3, memory, at(pad_layout::address)).key_x.pressed);
}

TEST_CASE("the left stick walks as WASD, runs tilted all the way and lets go with a margin") {
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.left_stick = glm::vec2(0.0f, -0.6f);
    const game_input walking = game_input_from_keys(frame_of(pad, memory, at(pad_layout::on_foot)), 0.0f, setup);
    CHECK(walking.forward_held);
    CHECK(!walking.run_held);
    pad.left_stick = glm::vec2(0.0f, -1.0f);
    CHECK(game_input_from_keys(frame_of(pad, memory, at(pad_layout::on_foot)), 0.0f, setup).run_held);
    // Easing back under the press but over the release still walks.
    pad.left_stick = glm::vec2(0.0f, -0.4f);
    CHECK(frame_of(pad, memory, at(pad_layout::on_foot)).key_w.is_down);
    pad.left_stick = glm::vec2(0.0f, -0.2f);
    CHECK(frame_of(pad, memory, at(pad_layout::on_foot)).key_w.released);
    // Diagonally, both ways.
    pad.left_stick = glm::vec2(0.7f, 0.7f);
    const input_state diagonal = frame_of(pad, memory, at(pad_layout::on_foot));
    CHECK(diagonal.key_d.is_down);
    CHECK(diagonal.key_s.is_down);
}

TEST_CASE("at a cart's wheel R2 is the throttle, L2 is S, the left stick only steers, R1 frees the cursor") {
    const pad_place wheel = at(pad_layout::wheel);
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.right_trigger = 1.0f;
    pad.left_stick = glm::vec2(-1.0f, 1.0f);
    const input_state driving = frame_of(pad, memory, wheel);
    const game_input throttle = game_input_from_keys(driving, 0.0f, setup);
    CHECK(throttle.forward_held);
    CHECK(!throttle.back_held);
    CHECK(!throttle.run_held);
    CHECK(throttle.strafe_left_held);
    CHECK(!driving.mouse_right.is_down);
    pad.right_trigger = 0.0f;
    pad.left_trigger = 1.0f;
    pad.left_stick = glm::vec2(0.0f, -1.0f);
    const game_input braking = game_input_from_keys(frame_of(pad, memory, wheel), 0.0f, setup);
    CHECK(braking.back_held);
    CHECK(!braking.forward_held);
    CHECK(!braking.rangefinder_held);
    CHECK(pressed_once(pad_button::r1, wheel).mouse_right.pressed);
    // With the cursor freed for the radio the triggers still drive; cross clicks.
    gamepad_memory freed;
    gamepad_state l2 = connected();
    l2.left_trigger = 1.0f;
    const input_state radio = frame_of(l2, freed, at(pad_layout::wheel, true));
    CHECK(radio.key_s.pressed);
    CHECK(!radio.mouse_left.is_down);
    CHECK(pressed_once(pad_button::cross, at(pad_layout::wheel, true)).mouse_left.pressed);
}

TEST_CASE("the last played of the keyboard and the controller is told, the right stick's own cursor warp aside") {
    gamepad_memory memory;
    CHECK(!with_gamepad({}, connected(), memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used);
    CHECK(with_gamepad({}, holding(pad_button::cross), memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used ==
          input_device::pad);
    // Held on, it is no new play.
    CHECK(!with_gamepad({}, holding(pad_button::cross), memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used);
    gamepad_state resting = connected();
    resting.right_stick = glm::vec2(0.05f, 0.0f);
    CHECK(!with_gamepad({}, resting, memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used);
    input_state typed;
    typed.played = true;
    CHECK(with_gamepad(typed, connected(), memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used == input_device::keyboard);
    input_state moved;
    moved.mouse_dx = 3.0f;
    CHECK(with_gamepad(moved, connected(), memory, at(pad_layout::on_foot), pad_tuning, setup, dt).used == input_device::keyboard);

    gamepad_state cursor = connected();
    cursor.right_stick = glm::vec2(1.0f, 0.0f);
    CHECK(with_gamepad({}, cursor, memory, at(pad_layout::menu, true), pad_tuning, setup, dt).used == input_device::pad);
    CHECK(!with_gamepad(moved, connected(), memory, at(pad_layout::menu, true), pad_tuning, setup, dt).used);
}

TEST_CASE("in a menu the stick and D-pad step once a push, cross accepts, circle backs out, L1 and R1 page") {
    const pad_place menu = at(pad_layout::menu, true);
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.left_stick = glm::vec2(0.0f, 1.0f);
    CHECK(frame_of(pad, memory, menu).down.pressed);
    const input_state still_held = frame_of(pad, memory, menu);
    CHECK(still_held.down.is_down);
    CHECK(!still_held.down.pressed);
    CHECK(!still_held.key_s.is_down);
    CHECK(pressed_once(pad_button::dpad_up, menu).up.pressed);
    CHECK(pressed_once(pad_button::cross, menu).enter.pressed);
    CHECK(!pressed_once(pad_button::cross, menu).space.pressed);
    CHECK(pressed_once(pad_button::circle, menu).escape.pressed);
    CHECK(pressed_once(pad_button::l1, menu).key_q.pressed);
    CHECK(pressed_once(pad_button::r1, menu).key_e.pressed);
}

TEST_CASE("the right stick looks as the mouse, right and down positive, by how long it is held") {
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.right_stick = glm::vec2(1.0f, 0.0f);
    const input_state right = frame_of(pad, memory, at(pad_layout::on_foot));
    CHECK(near(right.mouse_dx, pad_tuning.look_counts_per_second * dt, 0.001f));
    const game_input look = game_input_from_keys(right, 0.01f, setup);
    CHECK(look.look_yaw < 0.0f);  // turning right
    pad.right_stick = glm::vec2(0.0f, 1.0f);
    CHECK(game_input_from_keys(frame_of(pad, memory, at(pad_layout::on_foot)), 0.01f, setup).look_pitch < 0.0f);
    pad.right_stick = glm::vec2(0.05f, -0.05f);
    const input_state resting = frame_of(pad, memory, at(pad_layout::on_foot));
    CHECK(resting.mouse_dx == 0.0f);
    CHECK(resting.mouse_dy == 0.0f);
    const pad_frame twice = with_gamepad({}, [] { gamepad_state p = connected(); p.right_stick = glm::vec2(1.0f, 0.0f); return p; }(),
                                         memory, at(pad_layout::on_foot), pad_tuning, setup, 2.0f * dt);
    CHECK(near(twice.input.mouse_dx, 2.0f * right.mouse_dx, 0.001f));
}

TEST_CASE("with the cursor shown the right stick moves it and cross clicks") {
    gamepad_memory memory;
    gamepad_state pad = holding(pad_button::cross);
    pad.right_stick = glm::vec2(-1.0f, 0.0f);
    const pad_frame frame = with_gamepad({}, pad, memory, at(pad_layout::panel, true), pad_tuning, setup, dt);
    CHECK(frame.input.mouse_dx == 0.0f);
    CHECK(frame.cursor_travel.x < 0.0f);
    CHECK(near(frame.cursor_travel.x, -pad_tuning.cursor_heights_per_second * dt, 0.0001f));
    CHECK(frame.input.mouse_left.pressed);
    CHECK(!frame.input.space.pressed);
    // R2 held on foot frees the cursor: cross clicks the shelf or the radio, L2 too.
    CHECK(pressed_once(pad_button::cross, at(pad_layout::on_foot, true)).mouse_left.pressed);
    gamepad_memory trigger;
    gamepad_state l2 = connected();
    l2.left_trigger = 1.0f;
    CHECK(frame_of(l2, trigger, at(pad_layout::on_foot, true)).mouse_left.pressed);
}

TEST_CASE("over the ball R2 and a flick right swing back, the stick springing home does nothing, a flick left swings down") {
    game_state state = started_hole();
    address_looking_down(state);
    REQUIRE(!state.address.meter_elapsed);
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.right_trigger = 1.0f;
    const auto play = [&](const glm::vec2 stick) {
        pad.right_stick = stick;
        update_game(state, game_input_from_keys(frame_of(pad, memory, at(pad_layout::address)), 0.01f, setup), dt);
    };
    play(glm::vec2(0.0f));
    play(glm::vec2(0.5f, 0.0f));
    CHECK(!state.address.meter_elapsed);
    play(glm::vec2(1.0f, 0.0f));
    REQUIRE(state.address.meter_elapsed.has_value());
    play(glm::vec2(0.4f, 0.0f));
    play(glm::vec2(0.0f));
    CHECK(!state.address.swing_elapsed);
    play(glm::vec2(-1.0f, 0.0f));
    CHECK(state.address.swing_elapsed.has_value());
}

TEST_CASE("R2 tapped is a right click: looking up it aims at the view; dragged it is not") {
    gamepad_memory memory;
    gamepad_state pad = connected();
    pad.right_trigger = 1.0f;
    const pad_place address = at(pad_layout::address);
    CHECK(frame_of(pad, memory, address).mouse_right.pressed);
    pad.right_trigger = 0.0f;
    const input_state tap = frame_of(pad, memory, address);
    CHECK(tap.mouse_right.released);
    CHECK(game_input_from_keys(tap, 0.01f, setup).aim_at_view);

    pad.right_trigger = 1.0f;
    frame_of(pad, memory, address);
    pad.right_stick = glm::vec2(0.5f, 0.0f);
    frame_of(pad, memory, address);
    pad.right_trigger = 0.0f;
    CHECK(!game_input_from_keys(frame_of(pad, memory, address), 0.01f, setup).aim_at_view);

    // A mouse's own drag is not the controller's to decide.
    input_state mouse;
    mouse.mouse_right.is_down = true;
    mouse.right_drag_counts = 500.0f;
    pad.right_trigger = 1.0f;
    CHECK(frame_of(pad, memory, address, mouse).right_drag_counts == 500.0f);
}

TEST_CASE("a finger moving on the controller's touchpad drags, scrolls and plays nothing") {
    gamepad_memory memory;
    gamepad_state pad = connected();
    for (const glm::vec2 spot : {glm::vec2(0.2f, 0.5f), glm::vec2(0.9f, 0.1f)}) {
        pad.finger = spot;
        const pad_frame frame = with_gamepad({}, pad, memory, at(pad_layout::address), pad_tuning, setup, dt);
        CHECK(frame.input.touchpad_travel == glm::vec2(0.0f));
        CHECK(frame.input.wheel_steps == 0);
        CHECK(!frame.used);
    }
}

TEST_CASE("the touchpad clicked: the scorecard on its left, the compass on its right, a click with the cursor shown") {
    gamepad_state left = holding(pad_button::touchpad);
    left.finger = glm::vec2(0.2f, 0.5f);
    gamepad_memory memory;
    CHECK(game_input_from_keys(frame_of(left, memory, at(pad_layout::on_foot)), 0.0f, setup).scorecard_held);
    gamepad_state right = holding(pad_button::touchpad);
    right.finger = glm::vec2(0.8f, 0.5f);
    gamepad_memory other;
    CHECK(game_input_from_keys(frame_of(right, other, at(pad_layout::on_foot)), 0.0f, setup).compass_held);
    gamepad_memory pointing;
    CHECK(frame_of(right, pointing, at(pad_layout::panel, true)).mouse_left.pressed);
}

TEST_CASE("the map open: the D-pad up and down zoom a wheel notch a press") {
    const game_input in = game_input_from_keys(pressed_once(pad_button::dpad_up, at(pad_layout::map, true)), 0.0f, setup, false, true);
    CHECK(in.map_zoom_notches == 1);
    const game_input out = game_input_from_keys(pressed_once(pad_button::dpad_down, at(pad_layout::map, true)), 0.0f, setup, false, true);
    CHECK(out.map_zoom_notches == -1);
}

TEST_CASE("a controller unplugged lets go of everything it held; the keyboard's keys stay its own") {
    gamepad_memory memory;
    CHECK(frame_of(holding(pad_button::square), memory, at(pad_layout::on_foot)).key_f.is_down);
    input_state keys;
    keys.key_w.is_down = true;
    const input_state gone = frame_of(gamepad_state{}, memory, at(pad_layout::on_foot), keys);
    CHECK(gone.key_f.released);
    CHECK(!gone.key_f.is_down);
    CHECK(gone.key_w.is_down);
    CHECK(!gone.key_w.released);
}

TEST_CASE("the shipped controller tuning loads") {
    const std::optional<std::string> text = read_text_file(std::filesystem::path(asset_root()) / gamepad_tuning_path);
    REQUIRE(text.has_value());
    CHECK(parse_gamepad_tuning_from_text(*text).has_value());
    CHECK(!parse_gamepad_tuning_from_text("{}").has_value());
}

TEST_CASE("every key the game reads has a controller button, or is kept keyboard-only for a reason") {
    // Keys with no button of their own, and why. A new key goes on the
    // controller (core/gamepad.cpp and the table in docs/gameplay_rules.md) or here.
    const std::map<std::string, std::string> keyboard_only = {
        {"right_shift", "left_shift runs; the stick tilted all the way is it"},
        {"alt", "nothing plays it"},
        {"backspace", "typing in a text field"},
        {"key_t", "R2 tapped is the right click that aims at the view"},
        {"key_f1", "developer: the god menu"},
        {"key_f2", "developer: the look tuning panel"},
        {"key_f9", "developer: capture the view"},
        {"mouse_middle", "L3 over the ball is X, the same reset"},
    };
    std::ifstream header(std::string(MMORPGOLF_SOURCE_DIR) + "/core/input.h");
    REQUIRE(header.good());
    const std::regex button(R"(^\s*button_state\s+(\w+)\s*;)");
    std::vector<std::string> names;
    for (std::string line; std::getline(header, line);) {
        std::smatch match;
        if (std::regex_search(line, match, button)) { names.push_back(match[1]); }
    }
    REQUIRE(names.size() > 30);
    const auto on_pad = [](const std::string& name) {
        for (const pad_key& each : pad_keys()) {
            if (name == each.name) { return true; }
        }
        return false;
    };
    for (const std::string& name : names) {
        const bool covered = on_pad(name) != (keyboard_only.count(name) == 1);
        if (!covered) { std::fprintf(stderr, "input_state::%s: give it a controller button or keep it keyboard-only\n", name.c_str()); }
        CHECK(covered);
    }
    for (const auto& [name, reason] : keyboard_only) {
        CHECK(std::find(names.begin(), names.end(), name) != names.end());
    }

    // And each key in the controller's table is reachable by some button, somewhere, or the left stick.
    std::vector<button_state input_state::*> reached = {&input_state::key_w, &input_state::key_a, &input_state::key_s,
        &input_state::key_d, &input_state::up, &input_state::down, &input_state::left, &input_state::right,
        &input_state::left_shift};
    for (std::size_t button = 0; button < pad_button_count; ++button) {
        for (const pad_layout layout : {pad_layout::menu, pad_layout::on_foot, pad_layout::wheel, pad_layout::map,
                                        pad_layout::relief, pad_layout::address, pad_layout::panel}) {
            for (const bool cursor : {false, true}) {
                for (const float across : {0.2f, 0.8f}) {
                    reached.push_back(pad_binding_for(static_cast<pad_button>(button), at(layout, cursor), across, pad_tuning).key);
                }
            }
        }
    }
    for (const pad_key& each : pad_keys()) {
        const bool bound = std::find(reached.begin(), reached.end(), each.key) != reached.end();
        if (!bound) { std::fprintf(stderr, "input_state::%s: no button stands for it\n", each.name); }
        CHECK(bound);
    }
}
