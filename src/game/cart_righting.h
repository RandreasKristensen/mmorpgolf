#pragma once

// Who can stand a tipped cart back up: one golfer alone only with enough
// Strength (cart.lone_right_strength_level), otherwise two different golfers
// holding F at it together. The server decides it from its rows, offline
// the game from my save; both ask this. Pure.

#include <algorithm>
#include <cstdint>
#include <vector>

// The skill that lifts a cart alone.
inline constexpr const char* skill_strength = "strength";

// A golfer holding F at a tipped cart within reach, and their Strength level.
struct righting_holder {
    std::uint64_t account = 0;
    int strength_level = 0;
};

// Whether `holders` (everyone holding at that cart now) lift it. The same
// golfer listed twice is one golfer.
inline bool righting_holds(const std::vector<righting_holder>& holders, const int lone_strength_level) {
    std::vector<std::uint64_t> accounts;
    for (const righting_holder& holder : holders) {
        if (holder.strength_level >= lone_strength_level) {
            return true;
        }
        if (std::find(accounts.begin(), accounts.end(), holder.account) == accounts.end()) {
            accounts.push_back(holder.account);
        }
    }
    return accounts.size() >= 2;
}
