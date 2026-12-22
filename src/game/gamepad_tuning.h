#pragma once

// How a controller's sticks, triggers and touchpad read as the keyboard,
// mouse and touchpad (interface/gamepad.json, core/gamepad.h). GL-free.

#include <optional>
#include <string>

inline constexpr const char* gamepad_tuning_path = "interface/gamepad.json";

struct gamepad_tuning {
    // A stick inside this share of its travel is at rest.
    float stick_dead_zone = 0.0f;
    // A stick read as keys (WASD, the arrows) presses one past stick_press
    // and lets it go back inside stick_release.
    float stick_press = 0.0f;
    float stick_release = 0.0f;
    // The walking stick tilted this far runs, as Shift.
    float run_tilt = 0.0f;
    float trigger_press = 0.0f;
    float trigger_release = 0.0f;
    // The right stick as the mouse: counts a second at full tilt, the tilt
    // past the dead zone raised to look_curve_power for fine aim.
    float look_counts_per_second = 0.0f;
    float look_curve_power = 0.0f;
    // Counts a second at full tilt while the left button is held (a pull).
    float pull_counts_per_second = 0.0f;
    // Swipes a flick from rest to full tilt makes while the right button is held.
    float flick_swipes = 0.0f;
    // Window heights a second the stick moves a shown cursor at full tilt.
    float cursor_heights_per_second = 0.0f;
    // A laptop touchpad's scroll units for a finger across the whole pad.
    float touchpad_units_across = 0.0f;
    // The pad's height for its width (SDL reads both 0..1).
    float touchpad_height_share = 0.0f;
    // A touchpad click left of this share of its width, or right of it.
    float touchpad_split = 0.0f;
};

std::optional<gamepad_tuning> parse_gamepad_tuning_from_text(const std::string& text);
