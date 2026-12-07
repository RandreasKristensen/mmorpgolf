#pragma once

// Holding the watch is presentation, with a shared-clock timeline. Only a
// swing or another gesture using that wrist prevents raising it.
#include "game/address_view.h"

struct game_state;
struct game_input;

void update_watch(game_state& state, const game_input& input);
float my_watch_raise(const game_state& state);
eye_view my_watch_eye(const game_state& state);
