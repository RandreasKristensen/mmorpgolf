#pragma once

// Cart decisions shared by reducers and the native sync harness. Inputs are
// complete row values; a successful result replaces the cart row atomically.
// Driving, tipping and sinking are the server's own steps (movement_rules.h).

#include "game/net_types.h"
#include "game/play_area.h"
#include "play_rules.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct cart_decision {
    std::optional<room_cart> cart;
    std::string error;
};

cart_decision take_wheel_rule(const room_cart& cart, std::uint64_t account, const glm::vec3& player,
                              const game_tuning& tuning);
cart_decision leave_wheel_rule(const room_cart& cart, std::uint64_t account);
// Why `player` cannot hold F at `cart` to stand it up (a server error), or
// empty: it must lie tipped, within reach of its footprint (cart.board_reach
// and the server's slack), on its roof's side (cart_seats.h at_roof_side).
std::string hold_cart_error(const room_cart& cart, const glm::vec3& player, const game_tuning& tuning);
// Stands a tipped cart on its wheels where it lies, clear of the area's
// solids and `others` (cart_obstacles_of the other carts, people and bodies).
// Whether enough golfers hold it up is cart_righting.h's.
cart_decision right_cart_rule(const room_cart& cart, const game_tuning& tuning, const play_area& area,
                              const std::vector<solid>& others);
cart_decision tow_cart_rule(const room_cart& cart, const cart_pose& parking);

// Restores driving only after this fall has finished on its wheels.
cart_decision settle_cart_rule(const room_cart& cart, std::int64_t now_ms, const cart_spec& spec,
                               const game_tuning& tuning, const play_area& area, const std::vector<solid>& others);
