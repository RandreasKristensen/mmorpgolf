#pragma once

// What moves that a shot meets, as it stood when the shot was hit: the
// people on foot, the carts, the balls at rest and the flags lying out of
// their cups (game/green_flags.h). Online the server takes
// it from its rows and writes it into the shot's row, so every client
// replays the same flight; offline it is me and my cart. Someone moving
// into the flight afterwards is not hit. Pure, shared with the server.

#include "game/game_tuning.h"
#include "physics/solid.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

enum class snapshot_kind : std::uint8_t {
    person,
    cart,
    ball,
    body,  // a knocked-out golfer lying (game/fallen_body.h)
    flag   // a flagstick lying where it was laid
};

// The kind a coded number (a row) names, or nullopt.
inline std::optional<snapshot_kind> snapshot_kind_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(snapshot_kind::flag) ? std::optional<snapshot_kind>(static_cast<snapshot_kind>(index))
                                                                        : std::nullopt;
}

struct snapshot_entry {
    snapshot_kind kind = snapshot_kind::person;
    // A person's feet, a cart's ground under the middle of its seat, a ball's
    // centre, the middle of a body, a flag's foot.
    glm::vec3 position{0.0f};
    float yaw = 0.0f;  // a cart's, a body's or the way a flag's tip points
    bool shooter = false;  // the one who hit the shot
    // A person's account online; 0 for anyone else and for offline's me.
    std::uint64_t account = 0;
    float length = 0.0f;  // a flag's, in world units
};

// The entries as solids that stop the ball: a person a cylinder from their
// feet up (player.body_radius, rangefinder.person_height), a cart its body's
// box, a body its low box (body_solid), a ball its own size, a flag
// lying_flag_solid. The shooter's last, when there is one.
std::vector<solid> snapshot_solids(const std::vector<snapshot_entry>& entries, const game_tuning& tuning);

// One entry as the solid that stops the ball (what snapshot_solids makes of it).
solid snapshot_solid(const snapshot_entry& entry, const game_tuning& tuning);

// The entries that never move during a shot (balls at rest, bodies and flags lying) and
// those that do (people on foot and carts, with their accounts), each in the
// order given. The server plays a flight against the first and finds the
// second as their movement is played (ball_contact.h).
struct snapshot_split {
    std::vector<snapshot_entry> still;
    std::vector<snapshot_entry> movers;
};
snapshot_split split_snapshot(const std::vector<snapshot_entry>& entries);

// The entry of `entries` that solid number `solid_index` of snapshot_solids
// stands for (the shooter's solid being last), or none past the end.
std::optional<std::size_t> snapshot_entry_of_solid(const std::vector<snapshot_entry>& entries, std::size_t solid_index);
