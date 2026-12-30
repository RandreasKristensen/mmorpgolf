#include "core/gamepad.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>

namespace {
using key = button_state input_state::*;

pad_binding bind(const key to) { return pad_binding{to, 0}; }

// How far past the dead zone a tilt is, 0..1.
float past_dead_zone(const float tilt, const float dead_zone) {
    return tilt <= dead_zone ? 0.0f : (std::min(tilt, 1.0f) - dead_zone) / (1.0f - dead_zone);
}

// A stick's tilt past the dead zone raised to `power`, along its way.
glm::vec2 curved(const glm::vec2 stick, const float dead_zone, const float power) {
    const float tilt = glm::length(stick);
    if (tilt <= dead_zone) { return glm::vec2(0.0f); }
    return stick / tilt * std::pow(past_dead_zone(tilt, dead_zone), power);
}

// One way of a stick read as a key, held past press until back inside release.
bool stick_key(const bool was, const float along, const gamepad_tuning& tuning) {
    return along > (was ? tuning.stick_release : tuning.stick_press);
}

// A trigger read as a button, likewise.
bool trigger_held(const bool was, const float travel, const gamepad_tuning& tuning) {
    return travel > (was ? tuning.trigger_release : tuning.trigger_press);
}

// The controller's hold of a key added to the keyboard's.
void merge(button_state& into, const bool now, const bool was) {
    into.pressed = into.pressed || (now && !was);
    into.released = into.released || (!now && was && !into.is_down);
    into.is_down = into.is_down || now;
}
}

const std::vector<pad_key>& pad_keys() {
    static const std::vector<pad_key> keys = {
        {"up", &input_state::up},         {"down", &input_state::down},         {"left", &input_state::left},
        {"right", &input_state::right},   {"space", &input_state::space},       {"left_shift", &input_state::left_shift},
        {"ctrl", &input_state::ctrl},     {"enter", &input_state::enter},       {"tab", &input_state::tab},
        {"caps_lock", &input_state::caps_lock}, {"escape", &input_state::escape}, {"key_w", &input_state::key_w},
        {"key_a", &input_state::key_a},   {"key_s", &input_state::key_s},       {"key_d", &input_state::key_d},
        {"key_f", &input_state::key_f},   {"key_g", &input_state::key_g},       {"key_r", &input_state::key_r},
        {"key_b", &input_state::key_b},   {"key_c", &input_state::key_c},       {"key_m", &input_state::key_m},
        {"key_1", &input_state::key_1},   {"key_2", &input_state::key_2},       {"key_v", &input_state::key_v},
        {"key_q", &input_state::key_q},   {"key_n", &input_state::key_n},       {"key_e", &input_state::key_e},
        {"key_x", &input_state::key_x},   {"mouse_left", &input_state::mouse_left},
        {"mouse_right", &input_state::mouse_right},
    };
    return keys;
}

pad_binding pad_binding_for(const pad_button button, const pad_place& place, const float touch_across,
                            const gamepad_tuning& tuning) {
    if (place.layout == pad_layout::menu) {
        switch (button) {
        case pad_button::cross: return bind(&input_state::enter);
        case pad_button::circle:
        case pad_button::options: return bind(&input_state::escape);
        case pad_button::triangle: return bind(&input_state::key_r);
        case pad_button::l1: return bind(&input_state::key_q);
        case pad_button::r1: return bind(&input_state::key_e);
        case pad_button::dpad_up: return bind(&input_state::up);
        case pad_button::dpad_down: return bind(&input_state::down);
        case pad_button::dpad_left: return bind(&input_state::left);
        case pad_button::dpad_right: return bind(&input_state::right);
        case pad_button::l2:
        case pad_button::touchpad: return bind(&input_state::mouse_left);
        case pad_button::r2: return bind(&input_state::mouse_right);
        default: return {};
        }
    }
    const bool address = place.layout == pad_layout::address;
    const bool wheel = place.layout == pad_layout::wheel;
    const bool arrows = address || place.layout == pad_layout::panel || place.layout == pad_layout::relief;
    const bool map = place.layout == pad_layout::map;
    switch (button) {
    case pad_button::cross: return bind(place.cursor_shown ? &input_state::mouse_left : &input_state::space);
    case pad_button::circle:
    case pad_button::options: return bind(&input_state::escape);
    case pad_button::square: return bind(&input_state::key_f);
    case pad_button::triangle: return bind(&input_state::key_v);
    case pad_button::create: return bind(&input_state::key_m);
    case pad_button::l1: return bind(&input_state::key_q);
    // At the wheel R1 is the right button (the radio), as the triggers always drive.
    case pad_button::r1: return bind(wheel ? &input_state::mouse_right : &input_state::key_e);
    case pad_button::l3: return bind(address ? &input_state::key_x : &input_state::key_c);
    case pad_button::r3: return bind(address ? &input_state::key_r : &input_state::caps_lock);
    case pad_button::l2:
        if (wheel) { return bind(&input_state::key_s); }
        return bind(place.cursor_shown || address ? &input_state::mouse_left : &input_state::ctrl);
    case pad_button::r2: return bind(wheel ? &input_state::key_w : &input_state::mouse_right);
    case pad_button::touchpad:
        if (place.cursor_shown) { return bind(&input_state::mouse_left); }
        return bind(touch_across < tuning.touchpad_split ? &input_state::tab : &input_state::key_n);
    case pad_button::dpad_up:
        if (arrows) { return bind(&input_state::up); }
        return map ? pad_binding{nullptr, 1} : bind(&input_state::key_b);
    case pad_button::dpad_down:
        if (arrows) { return bind(&input_state::down); }
        return map ? pad_binding{nullptr, -1} : bind(&input_state::key_g);
    case pad_button::dpad_left: return bind(arrows ? &input_state::left : &input_state::key_1);
    case pad_button::dpad_right: return bind(arrows ? &input_state::right : &input_state::key_2);
    }
    return {};
}

pad_frame with_gamepad(const input_state& keys, const gamepad_state& pad, gamepad_memory& memory, const pad_place& place,
                       const gamepad_tuning& tuning, const setup_tuning& setup, const float dt) {
    pad_frame frame{keys, glm::vec2(0.0f), std::nullopt};
    input_state& out = frame.input;
    input_state now;  // what the controller holds this frame

    bool pad_played = false;
    std::array<bool, pad_button_count> held{};
    if (pad.connected) {
        held = pad.held;
        constexpr std::size_t l2 = static_cast<std::size_t>(pad_button::l2);
        constexpr std::size_t r2 = static_cast<std::size_t>(pad_button::r2);
        held[l2] = trigger_held(memory.held[l2], pad.left_trigger, tuning);
        held[r2] = trigger_held(memory.held[r2], pad.right_trigger, tuning);
    }
    for (std::size_t i = 0; i < pad_button_count; ++i) {
        if (held[i] && !memory.held[i]) {
            pad_played = true;
            const float across = pad.finger ? pad.finger->x : 0.0f;
            memory.bound[i] = pad_binding_for(static_cast<pad_button>(i), place, across, tuning);
            out.wheel_steps += memory.bound[i].wheel;
        }
        if (!held[i]) {
            memory.bound[i] = {};
        } else if (memory.bound[i].key != nullptr) {
            (now.*memory.bound[i].key).is_down = true;
        }
    }
    memory.held = held;

    // The left stick as keys: the arrows in a menu, at the wheel A and D, else WASD and Shift.
    const bool menu = place.layout == pad_layout::menu;
    const bool wheel = place.layout == pad_layout::wheel;
    const glm::vec2 walk = pad.connected ? pad.left_stick : glm::vec2(0.0f);
    const float along[4] = {-walk.x, walk.x, -walk.y, walk.y};
    const key ways[4] = {menu ? &input_state::left : &input_state::key_a, menu ? &input_state::right : &input_state::key_d,
                         menu ? &input_state::up : &input_state::key_w, menu ? &input_state::down : &input_state::key_s};
    for (std::size_t way = 0; way < 4; ++way) {
        const bool was = memory.stick_keys[way];
        memory.stick_keys[way] = stick_key(was, along[way], tuning);
        pad_played = pad_played || (memory.stick_keys[way] && !was);
        if (memory.stick_keys[way] && !(wheel && way >= 2)) { (now.*ways[way]).is_down = true; }
    }
    if (!menu && !wheel && glm::length(walk) >= tuning.run_tilt) { now.left_shift.is_down = true; }

    for (const pad_key& each : pad_keys()) { merge(out.*each.key, (now.*each.key).is_down, (memory.keys.*each.key).is_down); }
    const bool right_was_held = memory.keys.mouse_right.is_down;
    memory.keys = now;

    // The right stick as the mouse.
    const glm::vec2 look = pad.connected ? pad.right_stick : glm::vec2(0.0f);
    pad_played = pad_played || glm::length(look) > tuning.stick_press;
    const bool dragging = now.mouse_right.is_down;
    if (dragging && !right_was_held) { memory.drag_counts = 0.0f; }
    if (place.cursor_shown) {
        frame.cursor_travel = curved(look, tuning.stick_dead_zone, tuning.look_curve_power) * tuning.cursor_heights_per_second * dt;
        memory.flick_reach = 0.0f;
    } else if (dragging) {
        // Only the way out from rest drags: the stick springing back is no swipe back.
        const float reach = std::copysign(past_dead_zone(std::abs(look.x), tuning.stick_dead_zone), look.x);
        if (reach * memory.flick_reach < 0.0f) { memory.flick_reach = 0.0f; }
        const float outward = std::abs(reach) > std::abs(memory.flick_reach) ? reach - memory.flick_reach : 0.0f;
        memory.flick_reach = reach;
        const float counts = outward * tuning.flick_swipes * static_cast<float>(setup.swipe_drag_counts);
        out.mouse_dx += counts;
        memory.drag_counts += std::abs(counts);
    } else {
        memory.flick_reach = 0.0f;
        const bool pulling = now.mouse_left.is_down && place.layout == pad_layout::address;
        const float rate = pulling ? tuning.pull_counts_per_second : tuning.look_counts_per_second;
        const glm::vec2 counts = curved(look, tuning.stick_dead_zone, tuning.look_curve_power) * rate * dt;
        out.mouse_dx += counts.x;
        out.mouse_dy += counts.y;
    }
    // R2 held or let go: its own drag decides a click; the mouse's right button wins while it is used.
    if ((dragging || right_was_held) && !keys.mouse_right.is_down && !keys.mouse_right.released) {
        out.right_drag_counts = memory.drag_counts;
    }

    // The cursor the right stick warped last frame moves the mouse this one: no play of the mouse.
    const bool mouse_moved = !memory.moved_cursor && (keys.mouse_dx != 0.0f || keys.mouse_dy != 0.0f);
    memory.moved_cursor = frame.cursor_travel != glm::vec2(0.0f);
    if (keys.played || mouse_moved || keys.touchpad_travel != glm::vec2(0.0f)) {
        frame.used = input_device::keyboard;
    } else if (pad_played) {
        frame.used = input_device::pad;
    }
    return frame;
}
