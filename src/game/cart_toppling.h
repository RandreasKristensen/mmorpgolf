#pragma once

// A cart going over on an area's ground (physics/cart_fall.h), in the area's
// own units: the pose it lies in once it comes to rest, and the fall as it
// plays on the way there. The server and every client run it on the same
// area, so they agree on both. The ground it falls on is the one surface
// (sample_area), the area's walkable tops as well as its terrain.

#include "game/cart_seats.h"
#include "game/game_tuning.h"
#include "physics/cart_dynamics.h"
#include "physics/cart_fall.h"
#include "physics/solid.h"
#include "profiling/profiling.h"

#include <vector>

struct play_area;

// What a fall runs on: the area, the tuning and the cart's build.
struct toppling_world {
    const play_area& area;
    const game_tuning& tuning;
    const cart_spec& spec;
    frame_profile* profile = nullptr;
};

// The pose the cart lies in when it has gone over as `start` has it (its
// origin in the area's units, its velocity in m/s).
cart_pose lying_pose(const cart_fall_start& start, const toppling_world& world);

// The same complete fall in metres, including its duration in real seconds.
cart_rest toppling_rest(const cart_fall_start& start, const toppling_world& world);
bool cart_on_wheels(const cart_pose& pose, const toppling_world& world);

// The same fall played a step at a time, from its start to where it lies.
cart_fall begin_toppling(const cart_fall_start& start, const toppling_world& world);
cart_fall step_toppling(const cart_fall& fall, const toppling_world& world);
// The cart's pose in the fall as it is.
cart_pose toppling_pose(const cart_fall& fall, const toppling_world& world);

// The cart standing on its wheels where it lies (upright_over), on the
// ground and clear of every solid: the area's and `others` (the other carts,
// people, bodies), moved to the nearest spot where its body overlaps none.
cart_pose righted_pose(const cart_pose& lying, const play_area& area, const std::vector<solid>& others,
                       const game_tuning& tuning);

// Someone on foot at `spot`, moved clear of `cart`'s solid (lying, where it
// lies) and the area's: where whoever it threw out stands.
glm::vec3 clear_of_cart(const glm::vec3& spot, const cart_pose& cart, const play_area& area, const game_tuning& tuning);
