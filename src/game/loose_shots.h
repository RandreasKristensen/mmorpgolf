#pragma once

// Loose shots: a ball put among its golfer's spares while its shot still moved
// (a drop or a bay, game/my_balls.h), mine or another's, plays that shot on
// here to its rest, heard and traced as before. Presentation only: the spare
// (offline game_state::spare_balls, online its practice_ball row) is the ball,
// shown from its shot until that has played. Online my shot goes loose when
// the server's rows name it a spare, another's when their next shot starts.

#include "game/game_state.h"

#include <cstdint>

// My shot playing goes on as a loose shot; offline its ball is the spare `spare_id`.
void loosen_my_shot(game_state& state, std::uint64_t spare_id);

void update_loose_shots(game_state& state, float dt);

// Whether `spare` is still finishing its shot here: drawn from that shot, and
// not to hand (struck, lifted or met) until it rests.
bool spare_in_flight(const game_state& state, const spare_ball& spare);
