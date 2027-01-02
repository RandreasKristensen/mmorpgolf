#include "game/game_state.h"
#include "game/left_club_play.h"
#include "game/address_play.h"
#include "game/ball_lift.h"
#include "game/cart_push.h"
#include "game/course_care.h"
#include "game/course_session.h"
#include "game/flag_play.h"
#include "game/golf_bag.h"
#include "game/carried_clubs.h"
#include "game/my_balls.h"
#include "game/relief_play.h"
#include "game/hub_flow.h"
#include "game/hub_session.h"
#include "game/interactables.h"
#include "game/mode_dispatch.h"
#include "game/statistics.h"
#include "game/motion_sync.h"
#include "game/pacing.h"
#include "game/rangefinder.h"
#include "game/green_read.h"
#include "game/social_dap.h"
#include "game/walking.h"
#include "physics/vector_math.h"
#include <algorithm>

namespace {
// F with what is in reach (game/interactables.h). Teeing up also takes up the
// ball teed there, like any press beside the ball; with my ball in play on
// another hole it gives that hole up (owner: giving up happens at a tee, with
// no question). Online the server checks reach from where it last had me: it
// hears where I stand first.
void interact(game_state& state) {
    const std::optional<interactable> near = nearest_interactable(state);
    if (!near) {
        // Only a flag: holding F does what it does with it (game/flag_play.h).
        if (my_flag_action(state)) { state.ball_holding = ball_hold{}; }
        return;
    }
    switch (near->kind) {
    case interactable_kind::dap:
        request_dap(state, near->index); return;
    case interactable_kind::tee_book:
        state.hub_flow.screen = hub_screen::book; return;
    case interactable_kind::bus:
        // At the hub the bus just boards (cart or carry was chosen with the booking); on a course it offers the way back.
        if (state.kind == place_kind::hub) { request_bus_travel(state); } else { state.hub_flow.screen = hub_screen::bus; }
        return;
    case interactable_kind::booked_start:
        request_ball_preparation(state, net_command_type::start_booked_round); return;
    case interactable_kind::warmup:
        request_ball_preparation(state, net_command_type::tee_up, near->index, true); return;
    case interactable_kind::fallen_bag:
        take_bag_on_back(state);
        return;
    case interactable_kind::left_clubs:
        send_motion_now(state);
        pick_up_left_clubs(state);
        return;
    case interactable_kind::tipped_cart:
        start_righting(state, near->tipped);
        return;
    case interactable_kind::care:
        state.ball_holding = ball_hold{};
        return;
    case interactable_kind::cart_end:
        start_cart_push(state);
        return;
    case interactable_kind::ball:
    case interactable_kind::spare_ball:
    case interactable_kind::cup_ball:
        begin_ball_hold(state);
        return;
    case interactable_kind::bag:
        // At my cart's end a tap still opens it, when F lets go before bracing (game/cart_push.h).
        if (can_push_cart(state) && cart_push_end_here(state)) {
            start_cart_push(state);
        } else {
            open_bag_view(state);
        }
        return;
    case interactable_kind::collectible:
        send_motion_now(state);
        record_collectible_claim(state, state.world.collectibles[near->index]);
        return;
    case interactable_kind::retee:
        open_relief(state); return;
    case interactable_kind::tee: {
        if (state.place.rules.stations) {
            send_motion_now(state);
            if (tee_up_hub(state, near->index)) { step_up_to_ball(state); }
        } else {
            send_motion_now(state);
            if (tee_up(state, near->index, ball_in_play(state))) { step_up_to_ball(state); }
        }
        return;
    }
    }
}

// The arrow keys and the mouse: on foot they turn me, in a cart my head,
// slower through the rangefinder's zoom. Looking into my bag the arrows
// choose a club instead.
void look_around(game_state& state, const game_input& input, const float dt) {
    const player_tuning& tuning = state.tuning.player;
    const float slow = 1.0f / rangefinder_magnification(state);
    const float arrows = state.bag_view ? 0.0f : 1.0f;
    const float turn = tuning.turn_rate * turn_direction(input) * arrows * slow;
    const float look_yaw = input.look_yaw * slow;
    if (state.ride) {
        state.look.head_yaw = wrap_angle(state.look.head_yaw + turn * dt + look_yaw);
    } else {
        if (state.address.posture > 0.0f) {
            state.look.head_yaw = wrap_angle(state.look.head_yaw + turn * dt + look_yaw);
        } else {
            state.player.turn_rate = turn;
            state.player.yaw = wrap_angle(state.player.yaw + turn * dt + look_yaw);
        }
    }
    const float pitch =
        state.look.pitch + (tuning.look_pitch_rate * look_pitch_direction(input) * arrows * dt + input.look_pitch) * slow;
    state.look.pitch = std::clamp(pitch, -tuning.max_look_pitch, tuning.max_look_pitch);
}

// F and moving my bag as they reach the ground: pressed or let go in the
// air, they wait for me to land, and a hold in the air pauses.
game_input landed_press(game_state& state, const game_input& input) {
    player_state& player = state.player;
    game_input landed = input;
    if (!player.vertical.grounded) {
        player.interact_on_landing = player.interact_on_landing || input.interact;
        player.release_on_landing = player.release_on_landing ||
            (input.interact_released && (player.interact_on_landing || state.ball_holding));
        player.move_bag_on_landing = player.move_bag_on_landing || input.move_bag;
        landed.interact = false;
        landed.interact_released = false;
        landed.move_bag = false;
        return landed;
    }
    landed.interact = input.interact || player.interact_on_landing;
    landed.interact_released = input.interact_released || player.release_on_landing;
    landed.move_bag = input.move_bag || player.move_bag_on_landing;
    player.interact_on_landing = false;
    player.release_on_landing = false;
    player.move_bag_on_landing = false;
    return landed;
}

}

void update_walking(game_state& state, const game_input& input, const float dt, frame_profile* profile) {
    if (state.ride) { state.address.posture = 0.0f; state.address.follow_elapsed.reset(); }
    look_around(state, input, dt);
    const bool wants_step = input.forward_held || input.back_held || input.strafe_left_held || input.strafe_right_held;
    const bool acting = wants_step || input.jump || input.interact || input.move_bag || input.watch_held || input.carried_steps != 0;
    if (acting && state.address.posture > 0.0f) { state.address.follow_elapsed.reset(); }
    if (!state.address.follow_elapsed) {
        state.address.posture = std::max(0.0f, state.address.posture - dt / std::max(dt, state.tuning.camera.address_snap_seconds));
    }
    if (wants_step && !state.ride) {
        state.player.yaw = view_yaw(state);
        state.look.head_yaw = 0.0f;
    }
    if (dap_holds_movement(state)) { hold_on_foot(state, dt, profile); return; }
    if (state.ride) {
        stop_walking(state);
        update_cart(state, input, dt, profile);
        return;
    }

    const bool picking = update_bag_view(state, input, dt);
    if (picking && state.bag_view) {
        hold_on_foot(state, dt, profile);
        return;
    }
    if (!picking) { switch_carried_club(state, input.carried_steps); }
    const glm::vec3 before = state.player.position;
    // Reading the green keeps its slow steps, without a sprint or hop.
    game_input moving = input;
    if (crouch_held(state, input)) {
        moving.run_held = false;
        moving.jump = false;
    }
    update_pacing(state, moving);
    walk_steps(state, moving, dt, profile);
    walk_into_seat(state, moving, dt);
    const game_input pressed = landed_press(state, input);
    if (!picking && !state.handling && pressed.move_bag) {
        move_bag(state);
    }

    const float meters = horizontal_distance(state.player.position, before) * state.tuning.scale.meters_per_world_unit;
    record_movement(state, state.rewards.walking, state.walk_meters_pending, meters);
    record_distance(state, stat_walked_m, meters);

    if (!picking && !state.handling && state.player.vertical.grounded) {
        if (pressed.interact) {
            interact(state);
        }
        update_ball_hold(state, pressed, dt);
    }
    update_care_work(state, dt);
}

