#pragma once

// Choosing the club in hand and taking or returning clubs at the bag.
// Membership and selection are applied together; online a whole bag row wins.

#include "game/club_inventory.h"

#include <string>

struct game_state;
struct club_definition;

const club_definition* club_in_hand(const game_state& state);
club_inventory my_carried_clubs(const game_state& state);
int my_club_capacity(const game_state& state);
void apply_carried_clubs(game_state& state, const club_inventory& clubs);
void switch_carried_club(game_state& state, int steps);
bool take_bag_club(game_state& state, const std::string& id, std::size_t replacement);
