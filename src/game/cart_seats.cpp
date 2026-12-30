#include "game/cart_seats.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace {
// Towards `seat`'s side of the cart.
glm::vec3 seat_side(const cart_pose& cart, const cart_seat seat) {
    const glm::vec3 left = yaw_left(yaw_direction(cart.yaw));
    return front_seat(seat) == cart_seat::driver ? left : -left;
}

// How far behind the cart's middle `seat` is.
float seat_behind_middle(const cart_seat seat, const cart_tuning& tuning) {
    return rear_seat(seat) ? tuning.rear_seat_behind : 0.0f;
}
}

float game_top_speed(const cart_spec& spec, const cart_tuning& tuning) {
    return spec.top_speed_mps * tuning.time_scale;
}

glm::vec3 seat_position(const cart_pose& cart, const cart_seat seat, const cart_tuning& tuning) {
    return cart.position + seat_side(cart, seat) * tuning.seat_offset - yaw_direction(cart.yaw) * seat_behind_middle(seat, tuning);
}

float seat_yaw(const cart_pose& cart, const cart_seat seat) {
    return rear_seat(seat) ? wrap_angle(cart.yaw + glm::pi<float>()) : cart.yaw;
}

glm::vec3 step_out_position(const cart_pose& cart, const cart_seat seat, const cart_tuning& tuning) {
    return seat_position(cart, seat, tuning) + seat_side(cart, seat) * tuning.step_out_distance;
}

cart_pose cart_around_seat(const glm::vec3& feet, const float yaw, const cart_seat seat, const cart_tuning& tuning) {
    const cart_pose facing{feet, yaw};
    return cart_pose{feet - seat_side(facing, seat) * tuning.seat_offset + yaw_direction(yaw) * seat_behind_middle(seat, tuning),
                     yaw};
}

glm::vec3 bag_spot(const cart_pose& cart, const cart_seat seat, const cart_tuning& tuning) {
    if (cart.lying) {
        const float side = front_seat(seat) == cart_seat::driver ? tuning.seat_offset : -tuning.seat_offset;
        return cart.position + glm::mat3_cast(*cart.lying) * glm::vec3(side, 0.0f, -tuning.bag_behind_seat);
    }
    return seat_position(cart, front_seat(seat), tuning) - yaw_direction(cart.yaw) * tuning.bag_behind_seat;
}

namespace {
// How far a lying cart's roof must face sideways (the level share of its up)
// for it to have a roof side; nearer facing up or down it has none.
constexpr float roof_side_level = 0.5f;

// The footprint of the body box lying as `pose`: its corners along and across
// its yaw, and its lowest and highest.
solid lying_solid(const cart_pose& pose, const cart_tuning& tuning, const float height) {
    const glm::vec3 forward = yaw_direction(pose.yaw);
    const glm::vec3 left(forward.z, 0.0f, -forward.x);
    const glm::mat3 turn = glm::mat3_cast(*pose.lying);
    glm::vec3 low(1.0e9f);
    glm::vec3 high(-1.0e9f);
    for (const float side : {-tuning.body_half_width, tuning.body_half_width}) {
        for (const float up : {0.0f, height}) {
            for (const float along : {-tuning.body_back, tuning.body_front}) {
                const glm::vec3 offset = turn * glm::vec3(side, up, along);
                const glm::vec3 corner(glm::dot(offset, forward), offset.y, glm::dot(offset, left));
                low = glm::min(low, corner);
                high = glm::max(high, corner);
            }
        }
    }
    const float middle_along = 0.5f * (low.x + high.x);
    const float middle_across = 0.5f * (low.z + high.z);
    solid cart;
    cart.shape = solid_shape::box;
    cart.kind = solid_kind::cart;
    cart.base = pose.position + forward * middle_along + left * middle_across + glm::vec3(0.0f, low.y, 0.0f);
    cart.along = forward;
    cart.half_length = 0.5f * (high.x - low.x);
    cart.half_width = 0.5f * (high.z - low.z);
    cart.height = high.y - low.y;
    cart.stops_walker = true;
    cart.stops_cart = true;
    return cart;
}
}

solid cart_solid(const cart_pose& pose, const cart_tuning& tuning, const float height) {
    if (pose.lying) {
        return lying_solid(pose, tuning, height);
    }
    const glm::vec3 forward = yaw_direction(pose.yaw);
    solid cart;
    cart.shape = solid_shape::box;
    cart.kind = solid_kind::cart;
    cart.base = pose.position + forward * (0.5f * (tuning.body_front - tuning.body_back));
    cart.along = forward;
    cart.half_length = 0.5f * (tuning.body_front + tuning.body_back);
    cart.half_width = tuning.body_half_width;
    cart.height = height;
    cart.stops_walker = true;
    cart.stops_cart = true;
    return cart;
}

glm::vec3 nearest_footprint_point(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning) {
    const solid body = cart_solid(cart, tuning, 0.0f);
    const glm::vec3 left(body.along.z, 0.0f, -body.along.x);
    const glm::vec3 offset = from - body.base;
    const float along = std::clamp(glm::dot(offset, body.along), -body.half_length, body.half_length);
    const float across = std::clamp(glm::dot(offset, left), -body.half_width, body.half_width);
    return glm::vec3(body.base.x, from.y, body.base.z) + body.along * along + left * across;
}

bool at_roof_side(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning) {
    if (!cart.lying) {
        return true;
    }
    const glm::vec3 roof = horizontal(glm::mat3_cast(*cart.lying) * world_up);
    if (glm::length(roof) < roof_side_level) {
        return true;
    }
    return glm::dot(horizontal(from - cart_solid(cart, tuning, 0.0f).base), roof) > 0.0f;
}

float cart_reach_distance(const cart_pose& cart, const glm::vec3& from, const cart_tuning& tuning) {
    return horizontal_distance(nearest_footprint_point(cart, from, tuning), from);
}

cart_pose upright_over(const cart_pose& cart, const cart_tuning& tuning) {
    if (!cart.lying) {
        return cart;
    }
    const solid body = cart_solid(cart, tuning, 0.0f);
    const glm::vec3 middle = body.along * (0.5f * (tuning.body_front - tuning.body_back));
    return cart_pose{body.base - middle, cart.yaw, std::nullopt};
}

glm::vec3 seat_side_direction(const cart_pose& cart, const cart_seat seat) {
    return seat_side(cart, seat);
}

bool at_seat_door(const cart_pose& cart, const cart_seat seat, const glm::vec3& position, const cart_tuning& tuning) {
    const glm::vec3 offset = position - cart.position;
    const float out = glm::dot(glm::vec2(offset.x, offset.z), glm::vec2(seat_side(cart, seat).x, seat_side(cart, seat).z));
    const glm::vec3 forward = yaw_direction(cart.yaw);
    const float along = offset.x * forward.x + offset.z * forward.z + seat_behind_middle(seat, tuning);
    return out >= tuning.body_half_width && out <= tuning.body_half_width + tuning.door_depth &&
        std::abs(along) <= tuning.door_half_length;
}

cart_seat other_seat(const cart_seat seat) {
    switch (seat) {
    case cart_seat::driver: return cart_seat::passenger;
    case cart_seat::passenger: return cart_seat::driver;
    case cart_seat::behind_driver: return cart_seat::behind_passenger;
    case cart_seat::behind_passenger: return cart_seat::behind_driver;
    }
    return cart_seat::driver;
}

bool in_seat_reach(const cart_pose& cart, const cart_seat seat, const glm::vec3& position, const cart_tuning& tuning) {
    return horizontal_distance(seat_position(cart, seat, tuning), position) <= tuning.board_reach;
}

cart_pose parked_cart_pose(const glm::vec3& start, const glm::vec3& pin, const std::size_t slot, const cart_tuning& tuning) {
    const float yaw = yaw_towards(start, pin);
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 right = -yaw_left(forward);
    const float side = tuning.park_side_distance + static_cast<float>(slot) * tuning.park_spacing;
    return cart_pose{start + forward * tuning.park_ahead_distance + right * side, yaw};
}
