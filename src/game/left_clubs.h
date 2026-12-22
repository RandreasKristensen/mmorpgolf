#pragma once

// Clubs laid on the ground: at address only the club in hand is held, so the
// other carried clubs are laid in a row in front of the golfer, beyond the
// ball and in plain sight so they are not forgotten, where they stay until
// their owner picks them up. Pure; offline play and the server share it.

#include "game/club_carry_rules.h"
#include "game/club_holdings.h"
#include "game/play_area.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <string>
#include <vector>

struct laid_clubs {
    club_inventory clubs;
    std::vector<left_club> laid;
};

// The club in hand kept, the others laid side by side in front of feet
// facing `yaw`: beyond the ball at address (the furthest a stance stands from
// it is less than club_carry.laid_ahead), within reach, each head there and
// its shaft pointing away from the golfer, across the line of play, never
// along it where it could aim a stroke (Rules of Golf 10.2b(3)).
inline laid_clubs lay_spare_clubs(const club_inventory& clubs, const std::string& place_id, const glm::vec3& feet,
                                  const float yaw, const play_area& area, const club_carry_tuning& tuning) {
    laid_clubs result;
    const std::string held = held_club_id(clubs);
    if (!held.empty()) { result.clubs.carried = {held}; }
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 left = yaw_left(forward);
    const float middle = 0.5f * static_cast<float>(clubs.carried.size() >= 2 ? clubs.carried.size() - 2 : 0);
    for (const std::string& id : clubs.carried) {
        if (id == held) { continue; }
        const float slot = static_cast<float>(result.laid.size()) - middle;
        glm::vec3 at = feet + forward * tuning.laid_ahead + left * (slot * tuning.laid_apart);
        at.y = terrain_height(area, at);
        result.laid.push_back(left_club{id, place_id, at, yaw});
    }
    return result;
}

inline bool left_club_in_reach(const left_club& club, const std::string& place_id, const glm::vec3& feet,
                               const club_carry_tuning& tuning) {
    return club.place_id == place_id && horizontal_distance(club.position, feet) <= tuning.pickup_reach;
}

// The clubs taken from `left` (indexes, nearest first) into `clubs` while
// there is room: those in reach in this place.
struct picked_clubs {
    club_inventory clubs;
    std::vector<std::size_t> taken;
};

inline picked_clubs pick_up_left_clubs(const club_inventory& clubs, const std::vector<left_club>& left,
                                       const std::string& place_id, const glm::vec3& feet, const int capacity,
                                       const club_carry_tuning& tuning) {
    picked_clubs result{clubs, {}};
    std::vector<std::size_t> near;
    for (std::size_t i = 0; i < left.size(); ++i) {
        if (left_club_in_reach(left[i], place_id, feet, tuning)) { near.push_back(i); }
    }
    std::sort(near.begin(), near.end(), [&](const std::size_t a, const std::size_t b) {
        return horizontal_distance(left[a].position, feet) < horizontal_distance(left[b].position, feet);
    });
    for (const std::size_t i : near) {
        if (result.clubs.carried.size() >= static_cast<std::size_t>(std::max(capacity, 0))) { break; }
        if (carrying_club(result.clubs, left[i].club_id)) { continue; }
        result.clubs.carried.push_back(left[i].club_id);
        result.taken.push_back(i);
    }
    if (clubs.carried.empty() && !result.clubs.carried.empty()) { result.clubs.selected = 0; }
    return result;
}

// The club in hand made `id`: chosen when carried, else in place of the club in hand.
inline club_inventory with_club_in_hand(const club_inventory& clubs, const std::string& id) {
    club_inventory next = clubs;
    const auto found = std::find(next.carried.begin(), next.carried.end(), id);
    if (found != next.carried.end()) {
        next.selected = static_cast<std::size_t>(found - next.carried.begin());
    } else if (next.selected < next.carried.size()) {
        next.carried[next.selected] = id;
    } else {
        next.carried.push_back(id);
        next.selected = next.carried.size() - 1;
    }
    return next;
}
