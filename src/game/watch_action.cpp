#include "game/watch_action.h"

#include "game/address_play.h"
#include "game/game_state.h"
#include "game/mode_dispatch.h"
#include "game/rangefinder.h"
#include "game/social_dap.h"

void update_watch(game_state& state, const game_input& input) {
    const bool swinging = state.mode == game_mode::addressing &&
        (state.address.meter_elapsed || state.address.swing_elapsed);
    const bool wrist_in_dap = state.hand == handedness::left && active_dap(state, state.online.account_id) != nullptr;
    if (swinging || wrist_in_dap) { state.watch = {}; return; }
    // The same wrist's hand holds the compass up: it goes down first.
    state.watch = watch_changed(state.watch, input.watch_held && my_compass_raise(state) <= 0.0f,
        shared_unix_ms(state, state.local_unix_ms) * 1000, state.tuning.player.watch);
}

void update_compass(game_state& state, const game_input& input) {
    const bool swinging = state.mode == game_mode::addressing &&
        (state.address.meter_elapsed || state.address.swing_elapsed);
    // The dap is the right hand's; the compass is in the hand without the clubs.
    const bool hand_in_dap = state.hand == handedness::left && active_dap(state, state.online.account_id) != nullptr;
    if (swinging || hand_in_dap || state.righting) { state.compass = {}; return; }
    state.compass = watch_changed(state.compass, input.compass_held && !input.watch_held && !state.watch.held && my_watch_raise(state) <= 0.0f,
        shared_unix_ms(state, state.local_unix_ms) * 1000, state.tuning.player.compass);
}

float my_compass_raise(const game_state& state) {
    return watch_raise_at(state.compass, shared_unix_ms(state, state.local_unix_ms) * 1000, state.tuning.player.compass);
}

float my_watch_raise(const game_state& state) {
    return watch_raise_at(state.watch, shared_unix_ms(state, state.local_unix_ms) * 1000, state.tuning.player.watch);
}

eye_view my_watch_eye(const game_state& state) {
    return state.mode == game_mode::addressing ? my_address_eye(state)
        : eye_view{first_person_eye(state), first_person_look(state)};
}
