#include "game/bag_view.h"

#include "game/carried_clubs.h"
#include "game/game_input.h"
#include "game/game_state.h"
#include "game/golf_bag.h"
#include "game/left_club_play.h"
#include "physics/vector_math.h"

#include <algorithm>

namespace {
float eased(const float t) {
    const float x = clamp01(t);
    return x * x * (3.0f - 2.0f * x);
}

// A club I may highlight: in the bag, or carried (taking it puts it back).
bool choosable(const game_state& state, const std::size_t index) {
    return index < state.clubs.size() && !my_club_left_down(state, state.clubs[index].id);
}

// The next choosable club `steps` along (positive: up the bag, a longer club).
std::size_t stepped(const game_state& state, std::size_t from, const int steps) {
    const int direction = steps > 0 ? -1 : 1;
    for (int left = std::abs(steps); left > 0; --left) {
        for (int at = static_cast<int>(from) + direction; at >= 0 && at < static_cast<int>(state.clubs.size()); at += direction) {
            if (choosable(state, static_cast<std::size_t>(at))) {
                from = static_cast<std::size_t>(at);
                break;
            }
        }
    }
    return from;
}
}

void open_bag_view(game_state& state) {
    if (state.clubs.empty()) { return; }
    bag_look view;
    view.highlighted = std::min(state.selected_club, state.clubs.size() - 1);
    if (!choosable(state, view.highlighted)) { view.highlighted = stepped(state, view.highlighted, -1); }
    view.replacement = my_carried_clubs(state).selected;
    state.bag_view = view;
}

bool update_bag_view(game_state& state, const game_input& input, const float dt) {
    if (!state.bag_view) {
        return false;
    }
    if (input.cancel || !bag_in_reach(state) || state.clubs.empty()) {
        state.bag_view.reset();
        return true;
    }
    bag_look& view = *state.bag_view;
    switch_carried_club(state, input.carried_steps);
    view.open_seconds += dt;
    view.lift_seconds += dt;
    std::size_t highlighted = stepped(state, view.highlighted, input.bag_steps);
    if (input.bag_pointed && choosable(state, *input.bag_pointed)) { highlighted = *input.bag_pointed; }
    if (highlighted != view.highlighted) {
        view.highlighted = highlighted;
        view.lift_seconds = 0.0f;
    }
    const int count = my_club_capacity(state);
    view.replacement = count == 0 ? 0 : static_cast<std::size_t>(
        (static_cast<int>(view.replacement) + input.replacement_steps % count + count) % count);
    if (input.bag_slot_clicked && *input.bag_slot_clicked < static_cast<std::size_t>(count)) {
        view.replacement = *input.bag_slot_clicked;
    }
    if (input.bag_return_slot && *input.bag_return_slot < state.carried_clubs.size() && !state.handling) {
        const std::string id = state.carried_clubs[*input.bag_return_slot];
        if (take_bag_club(state, id, *input.bag_return_slot)) {
            view.replacement = std::min(view.replacement, state.carried_clubs.size());
        }
        return true;
    }
    // The setup stays open through handling; each further extra club is explicit.
    if ((input.interact || input.take_club) && !state.handling) {
        if (take_bag_club(state, state.clubs[view.highlighted].id, view.replacement)) {
            view.replacement = std::min(my_carried_clubs(state).selected, state.carried_clubs.size());
        }
    }
    return true;
}

bool club_in_my_bag(const game_state& state, const std::size_t index) {
    return index < state.clubs.size() &&
        std::find(state.carried_clubs.begin(), state.carried_clubs.end(), state.clubs[index].id) == state.carried_clubs.end() &&
        !my_club_left_down(state, state.clubs[index].id);
}

float bag_view_ease(const game_state& state) {
    const float seconds = state.tuning.player.bag_view.ease_seconds;
    return state.bag_view ? eased(seconds > 0.0f ? state.bag_view->open_seconds / seconds : 1.0f) : 0.0f;
}

float bag_club_lift(const game_state& state, const std::size_t index) {
    if (!state.bag_view || state.bag_view->highlighted != index) {
        return 0.0f;
    }
    const float seconds = state.tuning.player.bag_view.lift_seconds;
    return eased(seconds > 0.0f ? state.bag_view->lift_seconds / seconds : 1.0f);
}
