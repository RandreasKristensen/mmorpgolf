#include "game/prompts.h"

#include "game/golf_cart.h"
#include "game/golf_bag.h"
#include "game/interactables.h"
#include "game/text_ids.h"

#include <optional>
#include <string>

namespace {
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
        return {prompt_key::press_f, text_prompt_tipped_cart, {}};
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
        const bool hands_free = !bag_on_back(state) ||
            (near.kind != interactable_kind::ball && near.kind != interactable_kind::spare_ball);
        if (hands_free) { lines.push_back(press_line(state, near)); }
        hold_lifts = lifts_on_hold(state, near);
        if (hold_lifts) {
            lines.push_back({prompt_key::hold_f, text_prompt_pick_up_ball, {}});
        }
    }
    // Holding F works the flag where it lifts no ball: with only the flag in
    // reach, or at my ball by the cup.
    const std::optional<interactable> near = nearest_interactable(state);
    const bool hold_free = !near || near->kind == interactable_kind::ball || near->kind == interactable_kind::spare_ball;
    if (const std::optional<std::size_t> cup = flag_to_hold(state);
        cup && state.mode == game_mode::walking && hold_free && !hold_lifts) {
        lines.push_back({prompt_key::hold_f,
                         *cup < state.flags_in.size() && !state.flags_in[*cup] ? text_prompt_flag_in : text_prompt_flag_out, {}});
    }
    if (const std::optional<seat_door> door = seat_door_at(state); door && !seat_door_taken(state, *door)) {
        lines.push_back({prompt_key::walk_in, door->owner == 0 ? text_prompt_drive : text_prompt_ride, {}});
    }
    return lines;
}
