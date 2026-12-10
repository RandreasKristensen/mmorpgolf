#pragma once

// A golf cart going over and lying where it comes to rest. Its body is one
// rigid box (the track wide, twice the cg height tall, its body's length
// long) with its mass at the middle, dropped in fixed steps
// (cart_fall_step_seconds) onto the ground it is over: every corner that
// goes under the ground takes a push-out, a bounce of `restitution` of the
// speed it came in at and Coulomb friction, solved over a few passes. It
// tips over the wheel line it began turning about, lands on its side, and on
// ground steep enough, or if it was thrown over fast enough (a tripped
// cart), rolls on past it; it ends where the ground stops it, its lowest
// corner exactly on the ground. Metres and seconds. Pure, on det_math's
// functions and + - * / sqrt only, so the server's WASM and the game fall
// alike bit for bit.

#include "physics/cart_dynamics.h"

#include <functional>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

inline constexpr float cart_fall_step_seconds = 1.0f / 240.0f;

// Its critical sliding speed (NHTSA's CSV): the sideways speed which, stopped
// dead at the wheels on its side, turns it up over them. Its angular momentum
// about the wheel line, m v cg_height, becomes a turn of its inertia there, and
// its centre must rise from cg_height to the lever (the distance from the line
// to the centre): v = sqrt(2 g (lever - cg_height) inertia / mass) / cg_height.
float cart_critical_sliding_speed(const cart_spec& spec);

// How fast it turns about its wheel line as it goes over, in rad/s. Its wheels
// lifted, just beyond what carries it over its tipping point (a tip only
// starts once the pull has beaten its stability); tripped, the angular
// momentum of the sideways `speed` it lost at the wheels.
float cart_tip_roll_rate(const cart_spec& spec);
float cart_trip_roll_rate(const cart_spec& spec, float speed);

// What the cart is made of when it falls: its box's half sizes (across, up,
// along) and how far ahead of the middle of its seat the box's middle is.
struct cart_fall_shape {
    float mass_kg = 0.0f;
    glm::vec3 half_size{0.0f};
    float centre_ahead = 0.0f;
};
cart_fall_shape cart_fall_shape_of(const cart_spec& spec, float body_front, float body_back);

// What the ground does to a corner that goes into it, and when it counts as
// still: every corner slower than `rest_speed` for `rest_seconds`, or
// `max_seconds` of falling (a cart still rolling then is stopped where it is).
struct cart_fall_tuning {
    float restitution = 0.0f;
    float friction = 0.0f;
    float rest_speed = 0.0f;
    float rest_seconds = 0.0f;
    float max_seconds = 0.0f;
};

// How it began going over: the ground under the middle of its seat, which way
// it faced, what it was doing (velocity along the ground, turning) and how
// fast it turned about its wheel line, positive toward its left side. The
// ground it stood on tilts it as its four wheels sit.
struct cart_fall_start {
    glm::vec3 origin{0.0f};
    float yaw = 0.0f;  // see yaw_direction in physics/vector_math.h
    glm::vec2 velocity{0.0f};
    float yaw_rate = 0.0f;
    float roll_rate = 0.0f;
};

// The ground's height at x, z.
using ground_height_at = std::function<float(float x, float z)>;

// A cart in the air or on the ground, going over.
struct cart_fall {
    glm::vec3 centre{0.0f};  // its box's middle
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};  // its frame: x towards its left, y its roof, z its front
    glm::vec3 velocity{0.0f};
    glm::vec3 spin{0.0f};  // rad/s about the world axes
    float seconds = 0.0f;
    float still_seconds = 0.0f;
    bool resting = false;
};

// Where its frame (the middle of its seat on its wheels' ground) is: the
// origin and the way its front points, as a yaw.
struct cart_frame_pose {
    glm::vec3 origin{0.0f};
    glm::quat orientation{1.0f, 0.0f, 0.0f, 0.0f};
    float yaw = 0.0f;
};

cart_fall begin_cart_fall(const cart_fall_start& start, const cart_fall_shape& shape, const ground_height_at& ground);
// One cart_fall_step_seconds.
cart_fall step_cart_fall(const cart_fall& in, const cart_fall_shape& shape, const cart_fall_tuning& tuning,
                         const ground_height_at& ground);
// Where it is now, as it is.
cart_frame_pose cart_fall_frame(const cart_fall& fall, const cart_fall_shape& shape);

// Where it lies once it stops: dropped until its lowest corner is on the
// ground, never floating nor buried; and how long it took.
struct cart_rest {
    cart_frame_pose frame;
    float seconds = 0.0f;
};
cart_rest cart_fall_rest(const cart_fall_start& start, const cart_fall_shape& shape, const cart_fall_tuning& tuning,
                         const ground_height_at& ground);

// The yaw of a frame with this orientation: where its front points, seen from above.
float orientation_yaw(const glm::quat& orientation);

// Whether the bottom face faces the supporting wheel plane more directly
// than either side or end. Uses the landing alone, regardless of earlier turns.
bool cart_frame_on_wheels(const cart_frame_pose& frame, const cart_fall_shape& shape, const ground_height_at& ground);
