#pragma once

// A PS5-style controller played as the keyboard, mouse and touchpad (owner):
// every button, stick and the touchpad becomes the key, mouse button or
// movement it stands for in input_state before anything reads input, so every
// screen and action takes the controller with no work of its own, as
// core/touchpad_drag.h does for two fingers. What a button stands for depends
// on where I am (pad_layout) and is kept from its press to its release, so a
// held button never turns into another key. The layout is listed in
// docs/gameplay_rules.md and drawn nowhere yet. Pure; SDL-free.
//
// - Left stick: WASD; tilted past run_tilt, Shift too. In a menu, the arrows;
//   at a cart's wheel, A and D only (steering), as R2 is W and L2 S.
// - Right stick: the mouse. It looks; with the cursor shown it moves the
//   cursor; with R2 (the right button) held a flick out from rest drags
//   flick_swipes swipes that way (springing back drags nothing); with L2
//   held over the ball it pulls.
// - The touchpad: clicked only, by which half; its touch never drags (owner).

#include "core/input.h"
#include "game/game_tuning.h"
#include "game/gamepad_tuning.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

// The controller's buttons, by place on a DualSense (SDL's south, east, west
// and north for any other pad).
enum class pad_button {
    cross,
    circle,
    square,
    triangle,
    create,
    options,
    l1,
    r1,
    l3,
    r3,
    dpad_up,
    dpad_down,
    dpad_left,
    dpad_right,
    touchpad,  // the pad clicked
    l2,        // the triggers, pressed past trigger_press
    r2,
};
inline constexpr std::size_t pad_button_count = static_cast<std::size_t>(pad_button::r2) + 1;

// The controller as it is this frame, filled by event_loop.
struct gamepad_state {
    bool connected = false;
    std::array<bool, pad_button_count> held{};  // the triggers from their travel
    glm::vec2 left_stick{0.0f};  // -1..1, right and down positive
    glm::vec2 right_stick{0.0f};
    float left_trigger = 0.0f;  // 0..1
    float right_trigger = 0.0f;
    std::optional<glm::vec2> finger;  // the first finger on the touchpad, 0..1 across and down
};

enum class pad_layout {
    menu,     // a menu, the tee book, the results or a tour
    on_foot,  // walking or in a cart's seat with nothing open
    wheel,    // driving a cart with nothing open
    map,      // the course map open
    relief,   // choosing relief for my ball
    address,  // over my ball
    panel,    // the book or my bag open
};

struct pad_place {
    pad_layout layout = pad_layout::menu;
    bool cursor_shown = false;  // a free cursor is drawn: the mouse points, never looks
};

// What one button stands for while held: a key or mouse button, or a notch
// of the wheel (positive away) on its press.
struct pad_binding {
    button_state input_state::*key = nullptr;
    int wheel = 0;
};

// What the controller did before this frame.
struct gamepad_memory {
    std::array<bool, pad_button_count> held{};
    std::array<pad_binding, pad_button_count> bound{};
    std::array<bool, 4> stick_keys{};  // the left stick's left, right, up and down
    input_state keys;  // the keys and buttons the controller held last frame
    float flick_reach = 0.0f;  // how far out the right stick is along its flick, signed
    float drag_counts = 0.0f;  // since R2 went down, as input_state::right_drag_counts
    bool moved_cursor = false;  // the right stick moved the shown cursor last frame
};

// What the player last played with: its prompts are shown.
enum class input_device { keyboard, pad };

struct pad_frame {
    input_state input;
    // How far the shown cursor moves, in window heights, right and down.
    glm::vec2 cursor_travel{0.0f};
    // Played with this frame: a key, button, wheel or the mouse moved, or a
    // controller's button or stick past stick_press. The keyboard's
    // win a frame both play in.
    std::optional<input_device> used;
};

// A key or button the controller can stand for, by its name in input_state.
struct pad_key {
    const char* name = "";
    button_state input_state::*key = nullptr;
};
// Every one: a key added to input_state is given a button here, or kept
// keyboard-only by name in tests/gamepad_tests.cpp.
const std::vector<pad_key>& pad_keys();

// What a button stands for, pressed here; a touchpad click by where it is
// pressed (`touch_across`, 0..1).
pad_binding pad_binding_for(pad_button button, const pad_place& place, float touch_across, const gamepad_tuning& tuning);

// The keyboard and mouse this frame (`keys`) with the controller's added.
pad_frame with_gamepad(const input_state& keys, const gamepad_state& pad, gamepad_memory& memory, const pad_place& place,
                       const gamepad_tuning& tuning, const setup_tuning& setup, float dt);
