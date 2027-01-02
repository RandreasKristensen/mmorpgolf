#pragma once

// A club standing in a bag as drawn (renderer/bag_batch.h): its model and
// loft, its slot in the bag order (`slot` of `slots`, longest at the back) and
// how far it is lifted out (world units), looking into my bag.

#include <cstddef>
#include <string>

// How far from upright (radians) a carried club leans until its head is fitted
// to the ground (core/render_held.h).
inline constexpr float carried_club_level_lean = 0.8f;

struct render_bag_club {
    std::string model;
    float loft_degrees = 0.0f;
    std::size_t slot = 0;
    std::size_t slots = 1;
    float lift = 0.0f;
    float lean = carried_club_level_lean;  // carried, its shaft's from upright, head forward
};
