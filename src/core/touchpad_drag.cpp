#include "core/touchpad_drag.h"

#include <algorithm>
#include <limits>

input_state with_touchpad_drag(const input_state& keys, touchpad_drag& drag, const setup_tuning& setup, const float dt) {
    input_state out = keys;
    if (keys.mouse_right.is_down || keys.mouse_right.released) {
        drag = {};
        return out;
    }
    const bool moving = keys.touchpad_travel.x != 0.0f || keys.touchpad_travel.y != 0.0f;
    drag.grace_left = moving ? setup.touchpad_grace_seconds : std::max(0.0f, drag.grace_left - dt);
    const bool held = moving || drag.grace_left > 0.0f;
    out.mouse_right = button_state{held, held && !drag.held, !held && drag.held};
    if (held || drag.held) {
        // The scroll deltas are this drag, not a simultaneous wheel action.
        out.wheel_steps = 0;
        out.right_drag_counts = std::numeric_limits<float>::max();
    }
    const float counts = setup.swipe_wheel_amount > 0.0f
        ? static_cast<float>(setup.swipe_drag_counts) / setup.swipe_wheel_amount : 0.0f;
    out.mouse_dx += keys.touchpad_travel.x * counts;
    out.mouse_dy += keys.touchpad_travel.y * counts;
    drag.held = held;
    return out;
}
