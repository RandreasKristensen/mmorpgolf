#pragma once

// The relief picker: G anywhere with a played ball, or F at its tee.
// Wheel/arrows choose a rule, look at the drop spot, F confirms, Esc cancels.
#include "game/game_input.h"
#include "game/relief.h"
struct game_state;
void open_relief(game_state& state);
bool update_relief(game_state& state, const game_input& input);
float relief_club_length(const game_state& state);
std::optional<relief_result> selected_relief(const game_state& state);
void record_relief(game_state& state, relief_kind choice, const glm::vec3& point);
