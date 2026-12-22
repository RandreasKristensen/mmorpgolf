#pragma once

// My clubs laid down at address and picked up again (game/left_clubs.h), and
// every club lying in this place as drawn. Offline the save holds mine; online
// the left_club rows, mine in any room and others' in mine.

#include "game/club_holdings.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct game_state;

// My clubs lying anywhere: missing from my bag until I pick them up.
bool my_club_left_down(const game_state& state, const std::string& club_id);
// Mine in this place, as the pickup rule reads them (indexes as the save's
// offline; online in row order).
std::vector<left_club> my_left_clubs_here(const game_state& state);
// Every club lying in this place, mine and (online) others', as drawn.
struct lying_club {
    std::uint64_t owner = 0;  // 0: mine
    left_club club;
};
std::vector<lying_club> clubs_lying_here(const game_state& state);

// Stepping up to my ball: the spares are laid in front of me, beyond it.
void lay_spare_clubs(game_state& state);
// How far the nearest of my clubs lying in reach is, while my hands have room.
std::optional<float> left_clubs_in_reach(const game_state& state);
// F beside them: as many as my hands have room for, nearest first.
void pick_up_left_clubs(game_state& state);
