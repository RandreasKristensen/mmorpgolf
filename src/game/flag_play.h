#pragma once

// My hands and the greens' flags (game/green_flags.h): what F held does with
// one where I stand, and whether I hold one.

#include "game/green_flags.h"

#include <cstdint>
#include <optional>

struct game_state;

// Whose hands a flag is in, mine: my account online, 0 offline.
std::uint64_t my_flag_account(const game_state& state);

// Whether a flag is in my hands.
bool carrying_flag(const game_state& state);

// What F held does with a flag here, on foot, my ball moving or not (a shot
// keeps the flags it was struck with).
std::optional<flag_action> my_flag_action(const game_state& state);

// Where the flag in `carrier`'s hand is drawn, its pole `length_meters` long, in
// the hand their clubs are not in: on foot level across the hand, the flag
// ahead and a little higher (owner); in a cart upright. None when they are not in sight.
struct carried_flag {
    glm::vec3 foot{0.0f};
    glm::vec3 tip{0.0f};
    bool upright = false;
};
std::optional<carried_flag> carried_flag_at(const game_state& state, std::uint64_t carrier, float length_meters);

// F held: does it (record_flag_action), online from where the server has me.
void handle_flag_here(game_state& state);
