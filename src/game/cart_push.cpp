#include "game/cart_push.h"

#include "game/bag_view.h"
#include "game/body_contact.h"
#include "game/cart_seats.h"
#include "game/golf_bag.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "game/movement_step.h"
#include "physics/vector_math.h"

#include <cmath>

std::optional<cart_push_end> cart_push_end_here(const game_state& state) {
    if (is_online(state) || !own_cart(state) || !on_foot(state) || state.mode != game_mode::walking ||
        state.cart.motion.condition != cart_condition::upright) {
        return std::nullopt;
    }
    const cart_tuning& tuning = state.tuning.cart;
    const glm::vec3 forward = yaw_direction(state.cart.pose.yaw);
    const glm::vec3 offset = horizontal(state.player.position - state.cart.pose.position);
    const float along = glm::dot(offset, forward);
    const float across = glm::dot(offset, yaw_left(forward));
    if (std::abs(across) > tuning.body_half_width) {
        return std::nullopt;  // beside it: never pushed from a side
    }
    const bool behind = along < 0.0f;
    const glm::vec3 end_middle = state.cart.pose.position + forward * (behind ? -tuning.body_back : tuning.body_front);
    const float distance = horizontal_distance(end_middle, state.player.position);
    const bool beyond_end = behind ? along <= -tuning.body_back : along >= tuning.body_front;
    const bool facing_it = glm::dot(yaw_direction(state.player.yaw), behind ? forward : -forward) > 0.0f;
    if (!beyond_end || !facing_it || distance > tuning.push_reach) {
        return std::nullopt;
    }
    return cart_push_end{distance, behind ? 1.0f : -1.0f};
}

bool can_push_cart(const game_state& state) {
    return can_stand_cart_up(state) && !is_online(state);
}

void start_cart_push(game_state& state) {
    if (can_push_cart(state) && cart_push_end_here(state)) {
        state.pushing_cart = cart_brace{0.0f, bag_in_reach(state).has_value()};
        state.cart.unstepped_seconds = 0.0f;
    }
}

std::optional<float> braced_seconds(const game_state& state) {
    if (!state.pushing_cart || state.pushing_cart->held < state.tuning.cart.push_hold_seconds) {
        return std::nullopt;
    }
    return state.pushing_cart->held - state.tuning.cart.push_hold_seconds;
}

void update_cart_push(game_state& state, const bool brace_held, const bool released, const bool walking_on,
                      const float dt) {
    if (!state.pushing_cart) {
        return;
    }
    if (!brace_held || !on_foot(state) || state.cart.motion.condition != cart_condition::upright) {
        const bool tapped = released && !braced_seconds(state) && state.pushing_cart->bag_on_release;
        state.pushing_cart.reset();
        if (tapped && bag_in_reach(state)) {
            open_bag_view(state);
        }
        return;
    }
    const std::optional<cart_push_end> end = cart_push_end_here(state);
    if (end || braced_seconds(state)) {
        state.pushing_cart->held += dt;
    }
    if (!braced_seconds(state)) {
        return;
    }
    const bool pushing = end && walking_on;
    const cart_spec spec = my_cart_spec(state);
    const std::vector<solid> others = cart_obstacles(state);
    const float grip_scale = cart_grip_scale(current_effects(state), shot_unix_ms(state));
    state.cart.unstepped_seconds += dt;
    while (state.cart.unstepped_seconds >= cart_step_seconds) {
        state.cart.unstepped_seconds -= cart_step_seconds;
        // Pushed up to a walking pace, then only kept rolling: a newton keeps
        // its brake off. Not pushed, it stops as an unpushed cart does.
        float push = 0.0f;
        if (pushing) {
            const float speed = end->way * cart_forward_speed(state.cart.motion);
            push = end->way * (speed < state.tuning.cart.push_speed_mps ? state.tuning.cart.push_force_n : 1.0f);
        }
        step_predicted_cart(state, cart_controls{0.0f, 0.0f, push}, spec, grip_scale, others, nullptr);
    }
}
