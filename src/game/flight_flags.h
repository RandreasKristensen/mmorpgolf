#pragma once

// Flags handled while a ball moves (owner, 2026-12-09). A flight keeps the
// flag changes made during it (green_flags.h flag_change), each from its
// step on: a flag taken out of its cup or picked up is gone from the course,
// one laid down or put back joins it. A flag added this way that the ball
// then strikes deflected it (Rule 11.2; owner: whether meant or not): whoever
// added it gets two strokes, and the ball rests where it would have without
// that flag or, played from a putting green, is played again (ball_flight.h).
// A removed solid stays in the course no longer stopping the ball, and added
// ones follow every other, so each solid's index holds all flight long.
// Pure, shared with the server.

#include "game/green_flags.h"
#include "game/shot_simulation.h"

#include <cstddef>
#include <vector>

struct flagged_course {
    shot_course course;
    // course.dynamic from here on are the flags added during the flight.
    std::size_t added_from = 0;
    std::vector<std::size_t> added_by;  // for each, the change that added it
};

// `flown` (the course the flight was struck on) with the first `count` of
// `changes` made.
flagged_course course_after_flag_changes(const shot_course& flown, const std::vector<flag_change>& changes, std::size_t count,
                                         const game_tuning& tuning);

// The change added flag solid `index` of `course` came from, if it is one.
std::optional<std::size_t> adding_change(const flagged_course& course, std::size_t index);
