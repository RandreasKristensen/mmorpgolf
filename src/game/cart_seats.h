#pragma once

// Where a golf cart stands and where its seats are: plain geometry the game
// and the server share (game/golf_cart.h plays the cart; the server checks
// the reach to a seat and parks a room's carts with it). Pure.

#include "game/game_tuning.h"
#include "physics/cart_dynamics.h"
#include "physics/solid.h"

#include <cstddef>
#include <cstdint>
#include <optional>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

// The driver's seat is on the cart's left, the passenger's on its right.
// Behind each, facing back, is its rear seat (the flip seat) over the spot a
// bag straps into behind that front seat: it seats someone only while no bag
// is strapped there, and a bag straps there only while nobody sits in it.
enum class cart_seat {
    driver,
    passenger,
    behind_driver,
    behind_passenger
};
inline constexpr cart_seat cart_seats[] = {cart_seat::driver, cart_seat::passenger, cart_seat::behind_driver,
                                           cart_seat::behind_passenger};

// The seat a coded number (a row, a reducer argument) names, or nullopt.
inline std::optional<cart_seat> cart_seat_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(cart_seat::behind_passenger)
        ? std::optional<cart_seat>(static_cast<cart_seat>(index))
        : std::nullopt;
}
// One of the two rear seats.
inline bool rear_seat(const cart_seat seat) {
    return seat == cart_seat::behind_driver || seat == cart_seat::behind_passenger;
}
// The front seat on `seat`'s side (a front seat itself): a rear seat's bag
// spot is the one behind it.
inline cart_seat front_seat(const cart_seat seat) {
    return seat == cart_seat::behind_driver ? cart_seat::driver : seat == cart_seat::behind_passenger ? cart_seat::passenger : seat;
}
// The rear seat over the bag spot behind `seat`'s front seat.
inline cart_seat seat_behind(const cart_seat seat) {
    return front_seat(seat) == cart_seat::driver ? cart_seat::behind_driver : cart_seat::behind_passenger;
}

struct cart_pose {
    glm::vec3 position{0.0f};  // the ground under the middle of its seat
    float yaw = 0.0f;          // see yaw_direction in physics/vector_math.h
    // Tipped over and lying (physics/cart_fall.h): its frame's orientation
    // (x towards its left, y its roof, z its front), `position` where the
    // frame's origin is, `yaw` where its front points seen from above.
    std::optional<glm::quat> lying = std::nullopt;
};

// How a cart went over, to play its fall again (physics/cart_fall.h), and
// when it began on the shared clock (unix milliseconds): what everyone who
// sees it tipped replays, ending on the pose it lies in.
struct cart_toppling {
    cart_fall_start start;
    std::int64_t began_ms = 0;
};

// The top speed a cart of `spec` drives at in the game: its real governed
// speed times cart.time_scale.
float game_top_speed(const cart_spec& spec, const cart_tuning& tuning);

// Where someone sat in `seat` has their feet, and the way they face: a rear
// seat's is the cart's back.
glm::vec3 seat_position(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
float seat_yaw(const cart_pose& cart, cart_seat seat);
// Where someone stepping out of `seat` stands: beside it, outside the cart.
glm::vec3 step_out_position(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
// The cart someone sat in `seat` at `feet`, facing `yaw`, sits in.
cart_pose cart_around_seat(const glm::vec3& feet, float yaw, cart_seat seat, const cart_tuning& tuning);
// Where a bag strapped behind `seat`'s front seat is (on the ground under
// it, on a cart on its wheels).
glm::vec3 bag_spot(const cart_pose& cart, cart_seat seat, const cart_tuning& tuning);
// A cart at `pose` as a solid: its body's rectangle (cart.body_*), `height`
// tall, stopping people and carts. Lying, the upright box its body makes
// turned as it lies, enclosed by one standing on the ground along its yaw.
solid cart_solid(const cart_pose& pose, const cart_tuning& tuning, float height);
// The horizontal distance from `from` to the cart's footprint (cart_solid's),
// and the nearest point of it.
float cart_reach_distance(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning);
glm::vec3 nearest_footprint_point(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning);
// Whether `from` is on the side a tipped cart's roof faces, the only side it
// is lifted from (owner, 2026-12-28): under its lowest roof edge, never
// pulled over from its underside. Lying on its roof or its wheels, any side.
bool at_roof_side(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning);
// The cart standing on its wheels over where it lies (its footprint's middle,
// the same yaw); its height is as `cart`'s. An upright cart is itself.
cart_pose upright_over(const cart_pose& cart, const cart_tuning& tuning);
// Close enough (XZ) to `seat` to step into it.
bool in_seat_reach(const cart_pose& cart, cart_seat seat, const glm::vec3& position, const cart_tuning& tuning);
// Outwards from the cart on `seat`'s side.
glm::vec3 seat_side_direction(const cart_pose& cart, cart_seat seat);
// Standing at `seat`'s door (XZ): outside the cart's side there, within
// cart.door_depth of it and cart.door_half_length along it of the seat's middle.
bool at_seat_door(const cart_pose& cart, cart_seat seat, const glm::vec3& position, const cart_tuning& tuning);
// The other front seat of a cart (of a rear seat, the other rear seat).
cart_seat other_seat(cart_seat seat);

// Parking spot `slot` beside the hole whose start is `start`, facing down it
// towards `pin`: park_ahead_distance down the hole and park_side_distance to
// its right, each further slot park_spacing further out. Its height is the
// start's; place it on the ground with the area's heights.
cart_pose parked_cart_pose(const glm::vec3& start, const glm::vec3& pin, std::size_t slot, const cart_tuning& tuning);
