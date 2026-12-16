#include "core/key_bindings.h"

#include <algorithm>

game_input game_input_from_keys(const input_state& keys, const float mouse_look_radians, const setup_tuning& setup,
                                const bool bag_open) {
    game_input input;
    input.forward_held = keys.key_w.is_down;
    input.run_held = keys.left_shift.is_down || keys.right_shift.is_down;
    input.back_held = keys.key_s.is_down;
    input.strafe_left_held = keys.key_a.is_down;
    input.strafe_right_held = keys.key_d.is_down;
    input.turn_left_held = keys.left.is_down;
    input.turn_right_held = keys.right.is_down;
    input.look_up_held = keys.up.is_down;
    input.look_down_held = keys.down.is_down;
    // Mouse right and down are positive counts; the look turns left and up.
    const float mouse_yaw = -keys.mouse_dx * mouse_look_radians;
    const float mouse_pitch = -keys.mouse_dy * mouse_look_radians;
    // The left button held pulls the setup; the right button held past a
    // small movement turns the stance or swipes. Neither looks. Let go of
    // the right before that, it was a click: aim at the view.
    const bool dragged = keys.right_drag_counts > static_cast<float>(setup.drag_threshold_counts);
    if (keys.mouse_left.is_down) {
        input.pull_x = keys.mouse_dx;
        input.pull_y = keys.mouse_dy;
    } else if (keys.mouse_right.is_down && dragged) {
        input.stance_drag_yaw = mouse_yaw;
        input.swipe = keys.mouse_dx / static_cast<float>(std::max(1, setup.swipe_drag_counts));
    } else {
        input.look_yaw = mouse_yaw;
        input.look_pitch = mouse_pitch;
    }

    input.aim_at_view = (keys.mouse_right.released && !dragged) || keys.key_t.pressed;

    // The wheel away from me, like W and up, is more: a longer club in my
    // bag, and at address a longer backswing. A touchpad's two fingers up and
    // down step the backswing and my bag's highlight, and sideways the swap
    // mark, but never the carried club.
    input.backswing_steps = keys.wheel_steps + keys.touchpad_steps.y;
    input.carried_steps = static_cast<int>(keys.key_e.pressed) - (bag_open ? 0 : keys.wheel_steps);
    // Looking into my bag A and D (or the arrows) move the swap mark along the
    // club display: Q stays the watch and E the next carried club.
    input.replacement_steps = static_cast<int>(keys.key_d.pressed) - static_cast<int>(keys.key_a.pressed) +
        static_cast<int>(keys.right.pressed) - static_cast<int>(keys.left.pressed) - (input.run_held ? keys.wheel_steps : 0) +
        keys.touchpad_steps.x;
    input.bag_steps = keys.wheel_steps + static_cast<int>(keys.key_w.pressed) - static_cast<int>(keys.key_s.pressed) +
        static_cast<int>(keys.up.pressed) - static_cast<int>(keys.down.pressed);
    if (input.run_held) { input.bag_steps -= keys.wheel_steps; }
    input.bag_steps += keys.touchpad_steps.y;
    input.take_club = keys.mouse_left.pressed;
    input.move_bag = keys.key_b.pressed;
    input.reset_setup = keys.key_x.pressed || keys.mouse_middle.pressed;
    input.snap_view = keys.key_r.pressed;

    input.interact = keys.key_f.pressed;
    input.interact_held = keys.key_f.is_down;
    input.interact_released = keys.key_f.released;
    input.drop_practice_ball = keys.key_g.pressed;
    input.relief_steps = keys.wheel_steps + static_cast<int>(keys.down.pressed) - static_cast<int>(keys.up.pressed);
    input.swing = keys.space.pressed;
    input.jump = keys.space.pressed;
    input.cancel = keys.escape.pressed;
    input.use_smokable = keys.key_1.pressed;
    input.use_drinkable = keys.key_2.pressed;
    input.rangefinder_held = keys.ctrl.is_down;
    input.toggle_course_map = keys.key_m.pressed;
    input.scorecard_held = keys.tab.is_down;
    input.watch_held = keys.key_q.is_down;
    input.toggle_pacing = keys.caps_lock.pressed;
    input.crouch_held = keys.key_c.is_down;
    return input;
}
