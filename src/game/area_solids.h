#pragma once

// Everything that stands on a play area's ground as one list of solids
// (physics/solid.h), built once with the area (play_area::solids): tree trunks
// and their leaves, the poles of signs, fences and floodlights and the
// floodlights' lamp heads, the signs' boards, the fences' nets and the cart
// paths' slabs and raised turf mats. The ball meets all of them, the leaves as a porous canopy it
// flies through and the slabs as the surface it lands and rolls on; people
// and carts everything but leaves and lamp heads, and stand on the slabs.
// Restitution and friction come from the tuning's `solids`. The flagsticks
// are solids too, but of the flags' state, built when needed
// (flagstick_solids). Pure.

#include "game/game_tuning.h"
#include "game/green_flags.h"
#include "game/hole_data.h"
#include "physics/cup.h"
#include "physics/solid.h"

#include <vector>

struct play_area;

// The solids standing on `area` (its ground, cart paths, signs, fences and
// floodlights finished).
std::vector<solid> standing_solids(const play_area& area, const game_tuning& tuning);

// The flagsticks standing in their cups (`flags_in` by hole; a hole past its
// end has its flag in), each its real thickness to the ball and
// scale.flagstick_radius_meters to people and carts.
std::vector<solid> standing_flagstick_solids(const std::vector<cup>& cups, const std::vector<bool>& flags_in,
                                             const game_tuning& tuning);

// Every green's flagstick (game/green_flags.h): standing in its cup; lying
// where it was laid, which only the ball meets; carried, none.
std::vector<solid> flagstick_solids(const std::vector<cup>& cups, const std::vector<flag_out>& flags,
                                    const game_tuning& tuning);
