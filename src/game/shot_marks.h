#pragma once

// The marks a shot leaves: its divot from fairway, rough, a green or a grass
// tee, never a practice mat (the hole, and the turf thrown ahead,
// in one piece or broken by its own dice, more often whole on wet ground),
// its pitch mark where it first comes down on a green hard enough, a crater
// where it lands in sand and where a club explodes it out. Times are the
// shot's (shot_at plus when in its flight). The same record and result give
// the same marks on every machine. Ids are left 0 for the caller. Pure,
// shared with the server.

#include "game/club_definition.h"
#include "game/game_tuning.h"
#include "game/ground_marks.h"
#include "game/shot_simulation.h"

#include <vector>

struct shot_marks {
    std::vector<ground_mark> marks;
    std::vector<turf_piece> pieces;
};

shot_marks marks_from_shot(const shot_record& record, const shot_result& result, const club_definition& club,
                           const shot_course& course, const game_tuning& tuning);
