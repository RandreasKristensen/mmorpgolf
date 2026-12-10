#include "game/flag_shots.h"

#include "game/flag_play.h"
#include "game/game_state.h"
#include "game/mode_dispatch.h"
#include "game/remote_players.h"
#include "game/text_ids.h"
#include "game/world_word.h"

#include <algorithm>
#include <cmath>

namespace {
template <typename Playing>
void take_change(game_state& state, Playing& playing, const flag_change& change, const glm::vec3& drawn) {
    if (!playing.source || playing.elapsed >= playing.result.duration) {
        return;
    }
    flag_change made = change;
    made.step = static_cast<int>(std::ceil(std::max(0.0f, playing.elapsed) / shot_step_seconds));
    if (is_online(state)) {
        playing.predicted_flag = made;
        playing.predicted_flag_at = playing.elapsed;
    } else {
        if (!playing.flag_changes.empty()) {
            made.step = std::max(made.step, playing.flag_changes.back().step);
        }
        playing.flag_changes.push_back(made);
    }
    replay_from_rows(state, playing, drawn);
}

template <typename Playing>
void retract(const game_state& state, Playing& playing, const glm::vec3& drawn) {
    if (playing.predicted_flag && playing.elapsed - playing.predicted_flag_at > state.tuning.net.contact_prediction_hold_seconds) {
        playing.predicted_flag.reset();
        replay_from_rows(state, playing, drawn);
    }
}
}

void flag_changed_during_shots(game_state& state, const flag_change& change) {
    if (state.shot && state.ball) {
        take_change(state, *state.shot, change, state.ball->position);
    }
    for (auto& [account, shot] : state.remote_shots) {
        take_change(state, shot, change, remote_shot_position(shot));
    }
    for (remote_shot& shot : state.loose_shots) {
        take_change(state, shot, change, remote_shot_position(shot));
    }
}

void retract_overdue_flag_predictions(game_state& state) {
    if (state.shot && state.ball) {
        retract(state, *state.shot, state.ball->position);
    }
    for (auto& [account, shot] : state.remote_shots) {
        retract(state, shot, remote_shot_position(shot));
    }
    for (remote_shot& shot : state.loose_shots) {
        retract(state, shot, remote_shot_position(shot));
    }
}

void word_flag_penalty(game_state& state, const shot_result& result, const glm::vec3& at) {
    if (result.deflected && result.deflected->actor == my_flag_account(state)) {
        push_world_word(state, text_hud_flag_penalty, at);
    }
}
