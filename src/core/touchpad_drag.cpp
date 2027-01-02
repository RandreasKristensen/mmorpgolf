#include "core/touchpad_drag.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
// Adds travel towards whole steps and returns the steps it completed.
int whole_steps(float& step_travel, const float travel) {
    step_travel += travel;
    const float whole = std::trunc(step_travel);
    step_travel -= whole;
    return static_cast<int>(whole);
}
}

glm::vec2 touchpad_counts(const glm::vec2 travel, const setup_tuning& setup) {
    const float counts = setup.swipe_wheel_amount > 0.0f
        ? static_cast<float>(setup.swipe_drag_counts) / setup.swipe_wheel_amount : 0.0f;
    return travel * counts;
}

input_state with_touchpad_drag(const input_state& keys, touchpad_drag& drag, const setup_tuning& setup,
                               const touchpad_use use, const float dt) {
    input_state out = keys;
    if (use == touchpad_use::map || use == touchpad_use::map_zoomed) {
        touchpad_drag gesture;
        if (keys.touchpad_travel != glm::vec2(0.0f)) {
            const bool begins = drag.map_grace_left <= 0.0f;
            gesture.drags_map = begins ? use == touchpad_use::map_zoomed && !keys.ctrl.is_down : drag.drags_map;
            gesture.map_grace_left = setup.touchpad_grace_seconds;
            if (gesture.drags_map) {
                out.map_drag += touchpad_counts(keys.touchpad_travel, setup);
                out.touchpad_travel = glm::vec2(0.0f);
                out.wheel_steps = 0;
            }
        } else {
            gesture.drags_map = drag.drags_map;
            gesture.map_grace_left = std::max(0.0f, drag.map_grace_left - dt);
        }
        drag = gesture;
        return out;
    }
    if (keys.mouse_right.is_down || keys.mouse_right.released) {
        drag = {};
        return out;
    }
    const glm::vec2 travel = keys.touchpad_travel;
    const bool moving = travel != glm::vec2(0.0f);
    const bool pointing = use == touchpad_use::pointer && drag.held &&
        (keys.mouse_dx != 0.0f || keys.mouse_dy != 0.0f || keys.mouse_left.is_down);
    if (moving || pointing) {
        drag.grace_left = use == touchpad_use::pointer ? setup.touchpad_cursor_grace_seconds : setup.touchpad_grace_seconds;
    } else {
        drag.grace_left = std::max(0.0f, drag.grace_left - dt);
    }
    const bool held = moving || drag.grace_left > 0.0f;
    out.mouse_right = button_state{held, held && !drag.held, !held && drag.held};
    if (held || drag.held) {
        // The scroll deltas are this drag, not a simultaneous wheel action.
        out.wheel_steps = 0;
        out.right_drag_counts = std::numeric_limits<float>::max();
    }
    drag.held = held;
    if (!held) {
        drag.axis = touchpad_axis::undecided;
        drag.undecided_travel = glm::vec2(0.0f);
        drag.step_travel = glm::vec2(0.0f);
    }
    if (use == touchpad_use::pointer) {
        const glm::vec2 counts = touchpad_counts(travel, setup);
        out.mouse_dx += counts.x;
        out.mouse_dy += counts.y;
        return out;
    }
    if (!moving) {
        return out;
    }
    // The gesture's axis is the way it has gone furthest once it has gone
    // setup.touchpad_axis_lock_amount; the travel until then counts too.
    glm::vec2 counted = travel;
    if (drag.axis == touchpad_axis::undecided) {
        drag.undecided_travel += travel;
        const glm::vec2 so_far = drag.undecided_travel;
        if (std::abs(so_far.x) + std::abs(so_far.y) < setup.touchpad_axis_lock_amount) {
            return out;
        }
        drag.axis = std::abs(so_far.x) >= std::abs(so_far.y) ? touchpad_axis::sideways : touchpad_axis::up_down;
        counted = so_far;
        drag.undecided_travel = glm::vec2(0.0f);
    }
    if (drag.axis == touchpad_axis::up_down) {
        // Fingers pushed away are steps away, as the wheel rolled away.
        out.touchpad_steps.y = whole_steps(drag.step_travel.y, -counted.y);
    } else if (use == touchpad_use::bag) {
        out.touchpad_steps.x = whole_steps(drag.step_travel.x, counted.x);
    } else {
        out.mouse_dx += touchpad_counts(counted, setup).x;
    }
    return out;
}
