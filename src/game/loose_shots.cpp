#include "game/loose_shots.h"

#include "game/remote_players.h"

#include <algorithm>
#include <utility>

void loosen_my_shot(game_state& state, const std::uint64_t spare_id) {
    if (!state.shot || state.shot->elapsed >= state.shot->result.duration) {
        return;
    }
    shot_playback& mine = *state.shot;
    remote_shot loose;
    if (mine.source) {
        loose.input = mine.source->record.setup;
    }
    loose.result = std::move(mine.result);
    loose.correction = mine.correction;
    loose.source = std::move(mine.source);
    loose.contacts = std::move(mine.contacts);
    loose.flag_changes = std::move(mine.flag_changes);
    loose.blend = mine.blend;
    loose.watch = std::move(mine.watch);
    loose.elapsed = mine.elapsed;
    loose.next_event = mine.next_event;
    loose.trail = state.my_flight_line;
    loose.spare_id = spare_id;
    state.loose_shots.push_back(std::move(loose));
    state.shot.reset();
    state.my_flight_line = flight_line{};
}

void update_loose_shots(game_state& state, const float dt) {
    std::vector<remote_shot>& shots = state.loose_shots;
    for (auto it = shots.begin(); it != shots.end();) {
        it = play_remote_shot(state, *it, dt) ? std::next(it) : shots.erase(it);
    }
}

bool spare_in_flight(const game_state& state, const spare_ball& spare) {
    const auto finishing = [&spare](const remote_shot& shot) {
        if (!remote_shot_playing(shot)) {
            return false;
        }
        if (shot.spare_id != 0) {
            return shot.spare_id == spare.id;
        }
        return shot.source && spare.shot_at != 0 && shot.source->account_id == spare.account &&
            shot.source->record.setup.shot_at == spare.shot_at;
    };
    if (std::any_of(state.loose_shots.begin(), state.loose_shots.end(), finishing)) {
        return true;
    }
    // Another's ball put away before their next shot: their last shot still plays.
    const auto current = state.remote_shots.find(spare.account);
    return current != state.remote_shots.end() && finishing(current->second);
}
