#include "game/address_play.h"
#include "game/course_care.h"
#include "game/effects.h"
#include "game/body_contact.h"
#include "game/flag_play.h"
#include "game/golf_bag.h"
#include "game/green_flags.h"
#include "game/left_club_play.h"
#include "game/mode_dispatch.h"
#include "game/movement_step.h"
#include "game/walking.h"
#include "physics/vector_math.h"
#include <algorithm>

bool approach_ball(game_state& state, const game_input& input, const float dt, frame_profile* profile) {
    if (!state.address.approaching) { return false; }
    if (input.cancel || !state.ball || bag_on_back(state) || hands_full(state)) {
        state.address.approaching = false;
        return true;
    }
    const glm::vec3 target = state.address.setup.ball_start;
    if (target != state.ball->position) { state.address.approaching = false; return true; }
    const glm::vec3 stance = stance_at_address(state.area, state.address.setup, my_address_club(state),
        my_golfer_scale(state), state.tuning, profile).position;
    const float speed = effective_value(state.tuning.player.walk_speed, effect_target_walk_speed,
        current_effects(state), shot_unix_ms(state));
    const float remaining = horizontal_distance(state.player.position, stance);
    if (remaining <= speed * move_step_seconds && !state.player.vertical.grounded) {
        walk_steps(state, {}, dt, profile);
        return true;
    }
    if (remaining <= speed * move_step_seconds) {
        const auto moving = walking_obstacles(state);
        const auto& player = state.tuning.player;
        const body_move moved = move_body(body_obstacles{state.area.solids, state.area.solids_grid, moving, solid_mover::walker},
            circle_body(player.body_radius, 0.0f, player.step_up), state.player.position, stance);
        state.address.approaching = false;
        if (horizontal_distance(moved.position, stance) > 0.0001f) { return true; }
        state.mode = game_mode::addressing;
        stop_walking(state);
        update_addressing(state, {}, 0.0f, profile);
        lay_spare_clubs(state);
        refresh_shot_preview(state);
        return true;
    }
    const float gaze = view_yaw(state);
    state.player.yaw = yaw_towards(state.player.position, stance);
    state.look.head_yaw = wrap_angle(gaze - state.player.yaw);
    game_input walking;
    walking.forward_held = true;
    walk_steps(state, walking, std::min(dt, remaining / std::max(speed, 0.001f)), profile);
    if (state.player.against_obstacle) { state.address.approaching = false; }
    return true;
}

