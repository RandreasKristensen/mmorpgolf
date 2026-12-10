#pragma once

// Flags handled here while shots play (game/flight_flags.h). Every shot
// playing here takes the change from the step its ball has reached:
// offline for good; online my own change shows at once as a prediction,
// replaced by the server's row or, none by net.contact_prediction_hold_seconds,
// taken back. The flag's penalty is told to whoever put it in the way.

#include "game/green_flags.h"
#include "game/shot_simulation.h"

#include <glm/vec3.hpp>

struct game_state;

// `change` (its step unset) made now by me.
void flag_changed_during_shots(game_state& state, const flag_change& change);

// Online, each frame: predictions the server has not answered in time go.
void retract_overdue_flag_predictions(game_state& state);

// A shot that has played out: two strokes shown at `at` when the flag it
// struck was put in its way by me.
void word_flag_penalty(game_state& state, const shot_result& result, const glm::vec3& at);
