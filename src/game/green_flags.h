#pragma once

// The greens' flagsticks out of their cups (owner, 2026-12-09). F held at a
// cup takes its flag out into my hands; I carry it anywhere, in a cart too,
// until F held lays it on the ground at my feet or, at its own cup, puts it
// back. Anyone picks up a lying flag the same way. One flag in hand at a
// time, and a golfer holding one does not address a ball. Lying, only the
// ball meets it. Pure: offline and the server keep these rules alike.

#include "game/game_tuning.h"
#include "game/shot_snapshot.h"
#include "physics/cup.h"
#include "physics/solid.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

struct play_area;

struct flag_out {
    std::size_t hole = 0;
    // In someone's hands: their account online, 0 offline. Lying without one.
    std::optional<std::uint64_t> carrier;
    glm::vec3 foot{0.0f};  // lying: its foot on the ground
    float yaw = 0.0f;      // lying: the way its tip points from the foot
};

// Each hole's flag standing in its cup, by hole, for `holes` holes.
std::vector<bool> flags_in_of(const std::vector<flag_out>& flags, std::size_t holes);

// The holes whose flag is out, in either place (a shot's flags_out).
std::vector<int> holes_out(const std::vector<flag_out>& flags);

// The flag in `account`'s hands, if any.
const flag_out* flag_in_hands(const std::vector<flag_out>& flags, std::uint64_t account);

// Green `hole`'s flagstick length, in world units: its cup's own, else
// scale.pin_visual_height_meters.
float flagstick_length(const std::vector<cup>& cups, std::size_t hole, const game_tuning& tuning);

// The far end of a lying flag.
glm::vec3 lying_flag_tip(const flag_out& flag, const std::vector<cup>& cups, const game_tuning& tuning);

// The lying flags as a shot's snapshot holds them (snapshot_kind::flag).
std::vector<snapshot_entry> lying_flag_entries(const std::vector<flag_out>& flags, const std::vector<cup>& cups,
                                               const game_tuning& tuning);

// A lying flag `length` long as the solid only the ball meets.
solid lying_flag_solid(const glm::vec3& foot, float yaw, float length, const game_tuning& tuning);

enum class flag_action_kind : std::uint8_t { take_out, pick_up, lay_down, put_back };

struct flag_action {
    flag_action_kind kind = flag_action_kind::take_out;
    std::size_t hole = 0;
};

// A flag handled while a ball moves (game/flight_flags.h): from the shot step
// `step` the flag of `hole` standing in its cup (take_out, put_back) or lying
// at `foot` pointing `yaw` (pick_up, lay_down) leaves the course or joins it.
struct flag_change {
    int step = 0;
    flag_action_kind kind = flag_action_kind::take_out;
    std::size_t hole = 0;
    glm::vec3 foot{0.0f};
    float yaw = 0.0f;
    std::uint64_t actor = 0;  // whose hands: an account online, 0 offline
};

// The flag change `action` by `actor` makes, `flags` being the flags before
// and `after` after it; for a shot step not yet known (0).
flag_change change_of(const flag_action& action, std::uint64_t actor, const std::vector<flag_out>& flags,
                      const std::vector<flag_out>& after);

// What F held does with the flags for `account` standing at `position`,
// within `reach` (player.flag_reach; the server adds its slack): with a flag
// in hand, put it back at its own cup standing on the green, otherwise lay it
// down; else pick up the nearest lying flag, or take one out of a cup beside
// me on its green. A lying flag is in reach along its length.
std::optional<flag_action> flag_action_at(const std::vector<flag_out>& flags, const play_area& area,
                                          const glm::vec3& position, std::uint64_t account, float reach,
                                          const game_tuning& tuning);

// Where a flag laid down by someone at `position` facing `yaw` lies: its
// foot on the ground just past their feet, pointing the way they face.
flag_out laid_flag(std::size_t hole, const play_area& area, const glm::vec3& position, float yaw,
                   const game_tuning& tuning);

// The flags after `action` by `account` at `position` facing `yaw`, or
// nullopt when F held there would not do it (flag_action_at).
std::optional<std::vector<flag_out>> apply_flag_action(const std::vector<flag_out>& flags, const play_area& area,
                                                       const flag_action& action, std::uint64_t account,
                                                       const glm::vec3& position, float yaw, float reach,
                                                       const game_tuning& tuning);
