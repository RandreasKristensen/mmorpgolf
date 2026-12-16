#include "game/bag_sync.h"

#include "game/game_state.h"
#include "game/golf_bag.h"
#include "game/carried_clubs.h"
#include "game/mode_dispatch.h"

#include <algorithm>

namespace {
const room_bag* my_bag_row(const game_state& state) {
    const auto row = state.online.bags.find(state.online.account_id);
    return row != state.online.bags.end() ? &row->second : nullptr;
}

bool same_row(const room_bag& a, const room_bag& b) {
    return same_place(a.place, b.place) && a.club_in_hand == b.club_in_hand && a.carried_clubs == b.carried_clubs &&
        a.handled_at == b.handled_at;
}

// The handling the row says, from its start: nothing once it has played.
std::optional<bag_handling> row_handling(const game_state& state, const room_bag& row) {
    return row.handling && state.online.server_now != 0
        ? handling_since(*row.handling, row.handled_at, state.online.server_now, state.tuning.player) : std::nullopt;
}

club_inventory inventory_of(const room_bag& row) {
    const auto found = std::find(row.carried_clubs.begin(), row.carried_clubs.end(), row.club_in_hand);
    return {row.carried_clubs, static_cast<std::size_t>(found - row.carried_clubs.begin())};
}

bag_expectation& expectation(game_state& state) {
    if (!state.bag_expected) {
        state.bag_expected = bag_expectation{};
    }
    return *state.bag_expected;
}
}

void expect_bag_move(game_state& state) {
    bag_expectation& expected = expectation(state);
    if (!expected.place) {
        expected.place_seconds = 0.0f;
    }
    expected.place = state.bag;
}

void expect_club_taken(game_state& state) {
    bag_expectation& expected = expectation(state);
    if (!expected.club) {
        expected.club_seconds = 0.0f;
    }
    expected.club = my_carried_clubs(state);
}

void adopt_bag_row(game_state& state) {
    const room_bag* row = my_bag_row(state);
    if (row == nullptr) {
        return;
    }
    state.bag = row->place;
    apply_carried_clubs(state, inventory_of(*row));
    if (state.bag_view && !bag_in_reach(state)) { state.bag_view.reset(); }
    state.handling = row_handling(state, *row);
    state.bag_row_seen = *row;
    state.bag_expected.reset();
}

void reconcile_bag_row(game_state& state, const float dt) {
    const room_bag* row = is_online(state) ? my_bag_row(state) : nullptr;
    if (row == nullptr) {
        return;
    }
    if (!state.bag_row_seen && !state.bag_expected) {
        adopt_bag_row(state);
        return;
    }
    const bool changed = !state.bag_row_seen || !same_row(*state.bag_row_seen, *row);
    const std::optional<room_bag> seen_before = state.bag_row_seen;
    bag_expectation waiting = state.bag_expected.value_or(bag_expectation{});
    if (changed) {
        state.bag_row_seen = *row;
        // A change I did not ask for shows the row's own handling, if any.
        const bool handled_unasked = row->handling && !waiting.place && !waiting.club;
        if (waiting.place) {
            if (same_place(*waiting.place, row->place)) { waiting.place.reset(); }
        } else if (!same_place(state.bag, row->place)) {
            state.bag = row->place;
            if (state.handling && state.handling->kind == handling_kind::bag) { state.handling.reset(); }
        }
        if (waiting.club) {
            if (same_inventory(*waiting.club, inventory_of(*row))) { waiting.club.reset(); }
        } else if (!same_inventory(my_carried_clubs(state), inventory_of(*row))) {
            apply_carried_clubs(state, inventory_of(*row));
            if (state.handling && state.handling->kind == handling_kind::club) { state.handling.reset(); }
        }
        if (handled_unasked && (!seen_before || seen_before->handled_at != row->handled_at)) {
            state.handling = row_handling(state, *row);
        }
    }
    waiting.place_seconds += waiting.place ? dt : 0.0f;
    waiting.club_seconds += waiting.club ? dt : 0.0f;
    const float limit = state.tuning.net.max_unacked_seconds;
    if ((waiting.place && waiting.place_seconds > limit) || (waiting.club && waiting.club_seconds > limit)) {
        // Neither shown nor refused: lost, or the row has moved on. It wins.
        const glm::vec3 predicted = bag_position(state);
        adopt_bag_row(state);
        motion_sync_state& sync = state.motion_sync;
        ++sync.breaches;
        sync.reports.push_back(sync_breach{"bag_timeout", predicted, bag_position(state), sync.acknowledged, sync.last_refusal});
        return;
    }
    state.bag_expected = waiting.place || waiting.club ? std::optional<bag_expectation>(waiting) : std::nullopt;
}
