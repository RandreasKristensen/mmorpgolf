#pragma once

// A level natural tee or a raised artificial mat. `center` is the ground
// beneath it; a mat's backing and pile define both its model and walkable
// solid top. Ground levelling remains separate from the mat's thickness.

#include "game/game_tuning.h"
#include "game/hole_data.h"
#include "physics/ground_pad.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

struct tee_box {
    std::size_t hole = 0;    // index into play_area::holes of the hole it is for
    glm::vec3 center{0.0f};  // levelled ground beneath the tee
    glm::vec3 down_hole{0.0f, 0.0f, 1.0f};  // horizontal unit vector along its length
    float half_width = 0.0f;   // across the hole
    float half_length = 0.0f;  // down the hole
    float backing = 0.0f;
    float pile = 0.0f;
    bool grass = false;  // natural turf; a course world with tee_mats uses mats
};

// The box for `hole` (already placed in course coordinates), centred on its
// tee and facing `down_hole`; its height is its pad's level, known once the
// ground is built.
tee_box place_tee_box(const hole_data& hole, const glm::vec3& down_hole, const tee_box_tuning& tuning);

// The pad the ground is levelled into under `box`.
ground_pad tee_box_pad(const tee_box& box);

// True when `position` (horizontally) is on the box's top.
bool on_tee_box(const tee_box& box, const glm::vec3& position);
// How far `position` is (horizontally) from the box's edge; 0 on it.
float distance_from_tee_box(const tee_box& box, const glm::vec3& position);
// Where a golfer standing at `feet` tees a ball up: anywhere in the teeing
// area, as the Rules of Golf allow (6.2b), so right where they stand, kept
// `margin` inside the box's edges; nothing when they stand off it.
std::optional<glm::vec3> tee_where_standing(const tee_box& box, const glm::vec3& feet, float margin);

// Hole `hole`'s box among `boxes`, or null when it has none.
const tee_box* hole_tee_box(const std::vector<tee_box>& boxes, std::size_t hole);

// The same physical mat dimensions at a course tee or a hub bay.
void size_tee_mat(tee_box& box, const tee_box_tuning& tuning);
