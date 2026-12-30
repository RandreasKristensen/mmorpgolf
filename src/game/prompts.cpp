#include "game/prompts.h"

#include "game/cart_push.h"
#include "game/course_care.h"
#include "game/flag_play.h"
#include "game/golf_cart.h"
#include "game/golf_bag.h"
#include "game/interactables.h"
#include "game/text_ids.h"

#include <optional>
#include <string>

namespace {
const char* care_prompt(const care_action_kind kind) {
    switch (kind) {
    case care_action_kind::pick_up_turf: return text_prompt_turf_pick_up;
    case care_action_kind::replace_divot: return text_prompt_turf_replace;
    case care_action_kind::lay_turf: return text_prompt_turf_lay_down;
    case care_action_kind::take_bottle: return text_prompt_bottle_take;
    case care_action_kind::fill_divot: return text_prompt_divot_fill;
    case care_action_kind::return_bottle: return text_prompt_bottle_return;
    case care_action_kind::repair_mark: return text_prompt_mark_repair;
    case care_action_kind::take_rake: return text_prompt_rake_take;
    case care_action_kind::rake_sand: return text_prompt_rake_sand;
    case care_action_kind::lay_rake: break;
    }
    return text_prompt_rake_lay_down;
}

prompt_line press_line(const game_state& state, const interactable& near) {
    switch (near.kind) {
    case interactable_kind::dap:
        return {prompt_key::press_f, text_prompt_dap, {}};
    case interactable_kind::tee_book:
        return {prompt_key::press_f, text_prompt_tee_book, {}};
    case interactable_kind::bus:
        return {prompt_key::press_f, text_prompt_bus, {}};
    case interactable_kind::booked_start:
        return {prompt_key::press_f, text_prompt_tee_off, {}};
    case interactable_kind::warmup:
        return {prompt_key::press_f, text_prompt_warmup, {}};
    case interactable_kind::ball:
        return {prompt_key::press_f, text_prompt_address, {}};
    case interactable_kind::spare_ball:
        return {prompt_key::press_f, text_prompt_play_spare, {}};
    case interactable_kind::cup_ball:
        return {prompt_key::press_f, text_prompt_cup_ball, {}};
    case interactable_kind::collectible:
        return {prompt_key::press_f, text_prompt_collectible, {}};
    case interactable_kind::bag:
        return {prompt_key::press_f, text_prompt_bag, {}};
    case interactable_kind::fallen_bag:
        return {prompt_key::press_f, text_prompt_fallen_bag, {}};
    case interactable_kind::left_clubs:
        return {prompt_key::press_f, text_prompt_left_clubs, {}};
    case interactable_kind::tipped_cart:
        return {prompt_key::hold_f, text_prompt_tipped_cart, {}};
    case interactable_kind::cart_end:
        return {prompt_key::hold_f, text_prompt_push_cart, {}};
    case interactable_kind::care:
        if (const std::optional<care_action> care = my_care_action(state)) {
            return {prompt_key::hold_f, care_prompt(care->kind), {}};
        }
        break;
    case interactable_kind::retee:
        return {prompt_key::press_f, text_prompt_relief, {}};
    case interactable_kind::tee:
        if (state.place.rules.stations) {
            return {prompt_key::press_f, text_prompt_tee_station, {}};
        }
        // With my ball in play on another hole, teeing off gives that hole up.
        return {prompt_key::press_f, ball_in_play(state) ? text_prompt_give_up_tee_off : text_prompt_tee_off_hole,
                std::to_string(near.index + 1)};
    }
    return {prompt_key::press_f, text_prompt_address, {}};
}

const char* flag_prompt(const flag_action_kind kind) {
    switch (kind) {
    case flag_action_kind::take_out: return text_prompt_flag_out;
    case flag_action_kind::pick_up: return text_prompt_flag_pick_up;
    case flag_action_kind::lay_down: return text_prompt_flag_lay_down;
    case flag_action_kind::put_back: break;
    }
    return text_prompt_flag_in;
}

// Holding F lifts a practice ball or a spare one (game/ball_lift.h).
bool lifts_on_hold(const game_state& state, const interactable& near) {
    return near.kind == interactable_kind::spare_ball ||
        (near.kind == interactable_kind::ball && state.ball && state.ball->kind == ball_kind::practice);
}
}

std::vector<prompt_line> prompts_here(const game_state& state) {
    std::vector<prompt_line> lines;
    bool hold_lifts = false;
    if (interact_available(state)) {
        const interactable near = *nearest_interactable(state);
        const bool hands_free = ((!bag_on_back(state) && !hands_full(state)) ||
            (near.kind != interactable_kind::ball && near.kind != interactable_kind::spare_ball)) &&
            (near.kind != interactable_kind::tipped_cart || can_stand_cart_up(state));
        if (hands_free) { lines.push_back(press_line(state, near)); }
        // At my cart's end with my bag in reach, a tap opens the bag and a hold pushes (game/cart_push.h).
        if (hands_free && near.kind == interactable_kind::bag && can_push_cart(state) && cart_push_end_here(state)) {
            lines.push_back({prompt_key::hold_f, text_prompt_push_cart, {}});
        }
        hold_lifts = lifts_on_hold(state, near);
        if (hold_lifts) {
            lines.push_back({prompt_key::hold_f, text_prompt_pick_up_ball, {}});
        }
    }
    // Holding F works a flag where it lifts no ball: with nothing else in
    // reach, or at my ball.
    const std::optional<interactable> near = nearest_interactable(state);
    const bool hold_free = !near || near->kind == interactable_kind::ball || near->kind == interactable_kind::spare_ball;
    if (const std::optional<flag_action> flag = my_flag_action(state);
        flag && state.mode == game_mode::walking && hold_free && !hold_lifts) {
        lines.push_back({prompt_key::hold_f, flag_prompt(flag->kind), {}});
    }
    if (const std::optional<seat_door> door = seat_door_at(state); door && !seat_door_taken(state, *door)) {
        lines.push_back({prompt_key::walk_in, door->owner == 0 ? text_prompt_drive : text_prompt_ride, {}});
    }
    return lines;
}
