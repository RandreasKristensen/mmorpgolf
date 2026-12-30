#include "core/event_loop.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

namespace {
button_state* button_for_scancode(input_state& input, const SDL_Scancode scancode) {
    switch (scancode) {
    case SDL_SCANCODE_UP:
        return &input.up;
    case SDL_SCANCODE_DOWN:
        return &input.down;
    case SDL_SCANCODE_LEFT:
        return &input.left;
    case SDL_SCANCODE_RIGHT:
        return &input.right;
    case SDL_SCANCODE_SPACE:
        return &input.space;
    case SDL_SCANCODE_LSHIFT:
        return &input.left_shift;
    case SDL_SCANCODE_RSHIFT:
        return &input.right_shift;
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:
        return &input.ctrl;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:
        return &input.alt;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER:
        return &input.enter;
    case SDL_SCANCODE_TAB:
        return &input.tab;
    case SDL_SCANCODE_CAPSLOCK:
        return &input.caps_lock;
    case SDL_SCANCODE_BACKSPACE:
        return &input.backspace;
    case SDL_SCANCODE_ESCAPE:
        return &input.escape;
    case SDL_SCANCODE_W:
        return &input.key_w;
    case SDL_SCANCODE_A:
        return &input.key_a;
    case SDL_SCANCODE_S:
        return &input.key_s;
    case SDL_SCANCODE_D:
        return &input.key_d;
    case SDL_SCANCODE_G:
        return &input.key_g;
    case SDL_SCANCODE_F:
        return &input.key_f;
    case SDL_SCANCODE_R:
        return &input.key_r;
    case SDL_SCANCODE_B:
        return &input.key_b;
    case SDL_SCANCODE_C:
        return &input.key_c;
    case SDL_SCANCODE_M:
        return &input.key_m;
    case SDL_SCANCODE_1:
        return &input.key_1;
    case SDL_SCANCODE_2:
        return &input.key_2;
    case SDL_SCANCODE_V:
        return &input.key_v;
    case SDL_SCANCODE_Q:
        return &input.key_q;
    case SDL_SCANCODE_N:
        return &input.key_n;
    case SDL_SCANCODE_E:
        return &input.key_e;
    case SDL_SCANCODE_X:
        return &input.key_x;
    case SDL_SCANCODE_T:
        return &input.key_t;
    case SDL_SCANCODE_F1:
        return &input.key_f1;
    case SDL_SCANCODE_F2:
        return &input.key_f2;
    case SDL_SCANCODE_F9:
        return &input.key_f9;
    default:
        return nullptr;
    }
}

std::optional<pad_button> pad_button_for(const Uint8 button) {
    switch (static_cast<SDL_GamepadButton>(button)) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return pad_button::cross;
    case SDL_GAMEPAD_BUTTON_EAST: return pad_button::circle;
    case SDL_GAMEPAD_BUTTON_WEST: return pad_button::square;
    case SDL_GAMEPAD_BUTTON_NORTH: return pad_button::triangle;
    case SDL_GAMEPAD_BUTTON_BACK: return pad_button::create;
    case SDL_GAMEPAD_BUTTON_START: return pad_button::options;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return pad_button::l1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return pad_button::r1;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return pad_button::l3;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return pad_button::r3;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return pad_button::dpad_up;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return pad_button::dpad_down;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return pad_button::dpad_left;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return pad_button::dpad_right;
    case SDL_GAMEPAD_BUTTON_TOUCHPAD: return pad_button::touchpad;
    default: return std::nullopt;
    }
}

// A stick's axis -1..1, a trigger's 0..1.
float axis_share(const Sint16 value) {
    return std::clamp(static_cast<float>(value) / 32767.0f, -1.0f, 1.0f);
}

void read_gamepad(gamepad_state& pad, const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_OpenGamepad(event.gdevice.which) == nullptr) {
            SDL_Log("SDL_OpenGamepad failed: %s", SDL_GetError());
        }
        pad.connected = pad.connected || SDL_GetGamepadFromID(event.gdevice.which) != nullptr;
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (SDL_Gamepad* gamepad = SDL_GetGamepadFromID(event.gdevice.which)) { SDL_CloseGamepad(gamepad); }
        if (!SDL_HasGamepad()) { pad = gamepad_state{}; }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (const std::optional<pad_button> button = pad_button_for(event.gbutton.button)) {
            pad.held[static_cast<std::size_t>(*button)] = event.gbutton.down;
        }
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const float share = axis_share(event.gaxis.value);
        switch (static_cast<SDL_GamepadAxis>(event.gaxis.axis)) {
        case SDL_GAMEPAD_AXIS_LEFTX: pad.left_stick.x = share; break;
        case SDL_GAMEPAD_AXIS_LEFTY: pad.left_stick.y = share; break;
        case SDL_GAMEPAD_AXIS_RIGHTX: pad.right_stick.x = share; break;
        case SDL_GAMEPAD_AXIS_RIGHTY: pad.right_stick.y = share; break;
        case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: pad.left_trigger = std::max(0.0f, share); break;
        case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: pad.right_trigger = std::max(0.0f, share); break;
        default: break;
        }
        break;
    }
    case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_UP: {
        // The first finger on the first pad: where a click lands.
        if (event.gtouchpad.touchpad != 0 || event.gtouchpad.finger != 0) { break; }
        const glm::vec2 at(event.gtouchpad.x, event.gtouchpad.y);
        if (event.type == SDL_EVENT_GAMEPAD_TOUCHPAD_UP) {
            pad.finger.reset();
        } else {
            pad.finger = at;
        }
        break;
    }
    default:
        break;
    }
}

// SDL3 reports pointer positions and motion as floats; the game counts whole pixels.
int whole(const float value) {
    return static_cast<int>(std::lround(value));
}

void set_button(button_state& button, const bool down) {
    if (down && !button.is_down) {
        button.pressed = true;
    }
    if (!down && button.is_down) {
        button.released = true;
    }
    button.is_down = down;
}
}

input_state poll_events(const input_state& previous, gamepad_state& pad) {
    input_state input = next_frame_input(previous);
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        read_gamepad(pad, event);
        switch (event.type) {
        case SDL_EVENT_QUIT:
            input.quit_requested = true;
            break;
        case SDL_EVENT_TEXT_INPUT:
            input.text_typed += event.text.text;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            input.mouse_x = whole(event.motion.x);
            input.mouse_y = whole(event.motion.y);
            input.mouse_dx += event.motion.xrel;
            input.mouse_dy += event.motion.yrel;
            if (input.mouse_right.is_down) {
                input.right_drag_counts += std::abs(event.motion.xrel) + std::abs(event.motion.yrel);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input.played = true;
            input.wheel_steps += wheel_steps_away(event.wheel.integer_y, event.wheel.x, event.wheel.y,
                                                  event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
            if (touchpad_scroll(event.wheel.x, event.wheel.y)) {
                // The fingers' own way: a page scrolls against them.
                const float flip = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.0f : 1.0f;
                input.touchpad_travel += glm::vec2(-event.wheel.x, event.wheel.y) * flip;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            input.played = input.played || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            if (event.button.button == SDL_BUTTON_LEFT) {
                input.mouse_x = whole(event.button.x);
                input.mouse_y = whole(event.button.y);
                set_button(input.mouse_left, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            } else if (event.button.button == SDL_BUTTON_RIGHT) {
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !input.mouse_right.is_down) {
                    input.right_drag_counts = 0.0f;
                }
                set_button(input.mouse_right, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            } else if (event.button.button == SDL_BUTTON_MIDDLE) {
                set_button(input.mouse_middle, event.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
            }
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!event.key.repeat) {
                input.played = input.played || event.type == SDL_EVENT_KEY_DOWN;
                if (button_state* button = button_for_scancode(input, event.key.scancode)) {
                    set_button(*button, event.type == SDL_EVENT_KEY_DOWN);
                }
            }
            break;
        default:
            break;
        }
    }
    return input;
}

void set_mouse_captured(SDL_Window* window, const bool captured) {
    if (SDL_GetWindowRelativeMouseMode(window) == captured) {
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(window, captured)) {
        SDL_Log("SDL_SetWindowRelativeMouseMode failed: %s", SDL_GetError());
    }
}

void set_text_input_enabled(SDL_Window* window, const bool enabled) {
    if (enabled && !SDL_TextInputActive(window)) {
        SDL_StartTextInput(window);
    } else if (!enabled && SDL_TextInputActive(window)) {
        SDL_StopTextInput(window);
    }
}
