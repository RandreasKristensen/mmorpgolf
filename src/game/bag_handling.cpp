#include "game/bag_handling.h"

#include "game/game_state.h"
#include "game/net_types.h"
#include "physics/vector_math.h"

#include <algorithm>

float handling_seconds(const bag_handling& handling, const player_tuning& tuning) {
    return handling.kind == handling_kind::club ? tuning.club_swap_seconds : tuning.bag_handle_seconds;
}

float handling_progress(const bag_handling& handling, const player_tuning& tuning) {
    const float seconds = handling_seconds(handling, tuning);
    return seconds > 0.0f ? clamp01(handling.elapsed / seconds) : 1.0f;
}

void start_bag_handling(game_state& state, const bag_place& from) {
    bag_handling handling;
    handling.kind = handling_kind::bag;
    handling.from = from;
    handling.to = state.bag;
    state.handling = handling;
}

void start_club_swap(game_state& state, const std::string& club_out, const std::string& club_in) {
    bag_handling handling;
    handling.kind = handling_kind::club;
    handling.from = state.bag;
    handling.to = state.bag;
    handling.club_out = club_out;
    handling.club_in = club_in;
    state.handling = handling;
}

std::optional<bag_handling> handling_after(const bag_handling& handling, const player_tuning& tuning, const float dt) {
    bag_handling next = handling;
    next.elapsed += dt;
    return next.elapsed < handling_seconds(next, tuning) ? std::optional<bag_handling>(next) : std::nullopt;
}

std::optional<bag_handling> handling_since(const bag_handling& handling, const std::int64_t started_at, const std::int64_t now,
                                           const player_tuning& tuning) {
    bag_handling start = handling;
    start.elapsed = 0.0f;
    return handling_after(start, tuning, std::max(0.0f, server_seconds_between(started_at, now)));
}

void update_bag_handling(game_state& state, const float dt) {
    if (state.handling) {
        state.handling = handling_after(*state.handling, state.tuning.player, dt);
    }
}
