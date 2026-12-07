#pragma once

// Clubs kept outside the bag: those carried, and those left on a course.
// An offline save owns these implicitly; online rows name their owner.

#include "game/club_inventory.h"

#include <optional>
#include <string>
#include <vector>
#include <glm/vec3.hpp>

inline constexpr std::size_t golf_bag_club_limit = 14;

struct left_club {
    std::string club_id;
    std::string place_id;  // offline: the place it lies in; online its room's rows hold it
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
};

struct club_holdings {
    // Unset only until a fresh save is fitted to the loaded bag.
    std::optional<club_inventory> carried;
    std::vector<left_club> left;
};
