#include "doctest.h"

#include "physics/cart_fall.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>

namespace {
const cart_spec& shipped_cart() {
    const game_content& content = shipped_content();
    return *content.items.find(content.default_loadout.cart)->cart;
}

cart_fall_shape shipped_shape() {
    const cart_tuning& tuning = shipped_content().tuning.cart;
    return cart_fall_shape_of(shipped_cart(), tuning.body_front, tuning.body_back);
}

const cart_fall_tuning& shipped_fall() {
    return shipped_content().tuning.cart.fall;
}

// Ground rising `across` per metre towards +x and `ahead` towards +z.
ground_height_at plane(const float across, const float ahead) {
    return [across, ahead](const float x, const float z) { return 1.0f + across * x + ahead * z; };
}

// A cart at the origin of `ground` facing +z, going over to its left (positive `roll`).
cart_fall_start start_on(const ground_height_at& ground, const float roll, const glm::vec2& velocity = glm::vec2(0.0f)) {
    return cart_fall_start{glm::vec3(0.0f, ground(0.0f, 0.0f), 0.0f), 0.0f, velocity, 0.0f, roll};
}

// How far its lowest corner is over the ground at the pose it lies in.
float lowest_corner_gap(const cart_rest& rest, const ground_height_at& ground) {
    const cart_fall_shape shape = shipped_shape();
    const glm::mat3 turn = glm::mat3_cast(rest.frame.orientation);
    const glm::vec3 centre = rest.frame.origin + turn * glm::vec3(0.0f, shape.half_size.y, shape.centre_ahead);
    float lowest = 1000.0f;
    for (const float x : {-shape.half_size.x, shape.half_size.x}) {
        for (const float y : {-shape.half_size.y, shape.half_size.y}) {
            for (const float z : {-shape.half_size.z, shape.half_size.z}) {
                const glm::vec3 corner = centre + turn * glm::vec3(x, y, z);
                lowest = std::min(lowest, corner.y - ground(corner.x, corner.z));
            }
        }
    }
    return lowest;
}

// Its roof's direction where it lies.
glm::vec3 roof_of(const cart_rest& rest) {
    return glm::mat3_cast(rest.frame.orientation)[1];
}
}

TEST_CASE("a cart going over on flat ground lies on its side, its lowest corner on the ground, in about a second") {
    const ground_height_at flat = plane(0.0f, 0.0f);
    for (const float roll : {cart_tip_roll_rate(shipped_cart()), -cart_tip_roll_rate(shipped_cart())}) {
        const cart_rest rest = cart_fall_rest(start_on(flat, roll), shipped_shape(), shipped_fall(), flat);
        CHECK(std::abs(lowest_corner_gap(rest, flat)) < 0.001f);
        // Its roof points along the ground, to the side it went over to.
        CHECK(std::abs(roof_of(rest).y) < 0.15f);
        CHECK(roof_of(rest).x * roll > 0.5f);
        CHECK(rest.seconds > 0.4f);
        CHECK(rest.seconds < 3.0f);
    }
}

TEST_CASE("a cart going over across a slope lies on the ground, never floating nor buried") {
    for (const float rise : {0.15f, 0.3f, 0.5f}) {
        for (const float roll : {cart_tip_roll_rate(shipped_cart()), -cart_tip_roll_rate(shipped_cart())}) {
            const ground_height_at ground = plane(rise, 0.1f);
            const cart_rest rest = cart_fall_rest(start_on(ground, roll), shipped_shape(), shipped_fall(), ground);
            CHECK(std::abs(lowest_corner_gap(rest, ground)) < 0.001f);
        }
    }
}

TEST_CASE("a cart going over down a steep slope rolls on past its side, further than on flat ground") {
    const ground_height_at flat = plane(0.0f, 0.0f);
    const ground_height_at steep = plane(1.4f, 0.0f);
    // Going over to its left, downhill (the slope falls away to its left: rising towards -x).
    const ground_height_at downhill = plane(-1.4f, 0.0f);
    const float roll = cart_tip_roll_rate(shipped_cart());
    const cart_rest on_flat = cart_fall_rest(start_on(flat, roll), shipped_shape(), shipped_fall(), flat);
    const cart_rest rolled = cart_fall_rest(start_on(downhill, roll), shipped_shape(), shipped_fall(), downhill);
    CHECK(std::abs(lowest_corner_gap(rolled, downhill)) < 0.001f);
    CHECK(horizontal_distance(rolled.frame.origin, glm::vec3(0.0f)) > 3.0f * horizontal_distance(on_flat.frame.origin, glm::vec3(0.0f)));
    // A slope it can lie on, going over uphill, holds it where it fell.
    const cart_rest uphill = cart_fall_rest(start_on(steep, roll), shipped_shape(), shipped_fall(), steep);
    CHECK(std::abs(lowest_corner_gap(uphill, steep)) < 0.001f);
    CHECK(horizontal_distance(uphill.frame.origin, glm::vec3(0.0f)) < horizontal_distance(rolled.frame.origin, glm::vec3(0.0f)));
}

TEST_CASE("a trip slower than the critical sliding speed settles back on its wheels, faster it goes over onto its side") {
    const ground_height_at flat = plane(0.0f, 0.0f);
    const cart_spec& cart = shipped_cart();
    const float csv = cart_critical_sliding_speed(cart);
    const cart_rest slow = cart_fall_rest(start_on(flat, cart_trip_roll_rate(cart, 0.5f * csv)), shipped_shape(), shipped_fall(), flat);
    const cart_rest fast = cart_fall_rest(start_on(flat, cart_trip_roll_rate(cart, 1.3f * csv)), shipped_shape(), shipped_fall(), flat);
    CHECK(roof_of(slow).y > 0.95f);
    CHECK(std::abs(roof_of(fast).y) < 0.2f);
    CHECK(std::abs(lowest_corner_gap(fast, flat)) < 0.001f);
}

TEST_CASE("the same fall always ends in exactly the same pose, and a played fall ends where the whole fall does") {
    const ground_height_at ground = plane(0.3f, -0.2f);
    const cart_fall_start start = start_on(ground, cart_tip_roll_rate(shipped_cart()), glm::vec2(1.5f, 2.0f));
    const cart_rest first = cart_fall_rest(start, shipped_shape(), shipped_fall(), ground);
    const cart_rest second = cart_fall_rest(start, shipped_shape(), shipped_fall(), ground);
    CHECK(std::memcmp(&first, &second, sizeof first) == 0);

    cart_fall played = begin_cart_fall(start, shipped_shape(), ground);
    int steps = 0;
    while (!played.resting) {
        played = step_cart_fall(played, shipped_shape(), shipped_fall(), ground);
        ++steps;
    }
    const cart_frame_pose lying = cart_fall_frame(played, shipped_shape());
    CHECK(near(lying.origin, first.frame.origin, 0.02f));
    CHECK(near(played.seconds, first.seconds, 0.0001f));
    CHECK(steps == static_cast<int>(std::lround(played.seconds / cart_fall_step_seconds)));
}

TEST_CASE("a cart that keeps rolling is stopped where it is after max_seconds") {
    const ground_height_at cliff = plane(-6.0f, 0.0f);
    const cart_rest rest = cart_fall_rest(start_on(cliff, cart_tip_roll_rate(shipped_cart())), shipped_shape(), shipped_fall(), cliff);
    CHECK(rest.seconds <= shipped_fall().max_seconds + cart_fall_step_seconds);
    CHECK(std::abs(lowest_corner_gap(rest, cliff)) < 0.001f);
}

TEST_CASE("cart wheels-down landings follow the supporting slope and ignore complete flips") {
    const cart_fall_shape shape = shipped_shape();
    for (const float rise : {0.0f, 0.4f, -0.8f}) {
        const ground_height_at ground = plane(rise, 0.2f);
        const cart_fall standing = begin_cart_fall(start_on(ground, 0.0f), shape, ground);
        for (const int flips : {0, 1, 10}) {
            cart_fall landed = standing;
            landed.orientation *= glm::angleAxis(static_cast<float>(flips) * 2.0f * glm::pi<float>(), glm::vec3(0, 0, 1));
            CHECK(cart_frame_on_wheels(cart_fall_frame(landed, shape), shape, ground));
            for (const float angle : {0.5f * glm::pi<float>(), glm::pi<float>()}) {
                cart_fall down = landed;
                down.orientation *= glm::angleAxis(angle, glm::vec3(0, 0, 1));
                CHECK(!cart_frame_on_wheels(cart_fall_frame(down, shape), shape, ground));
            }
        }
    }
}

TEST_CASE("a cart can finish a fall on its wheels after more than ten complete flips") {
    const ground_height_at flat = plane(0.0f, 0.0f);
    const cart_fall_shape shape = shipped_shape();
    bool landed_on_wheels = false;
    for (const float spin : {16.0f, 18.0f, 20.0f, 22.0f, 24.0f, 26.0f, 28.0f, 30.0f}) {
        cart_fall fall = begin_cart_fall(start_on(flat, 0.0f), shape, flat);
        fall.centre.y += 100.0f;
        fall.spin.z = spin;
        float airborne_turn = 0.0f;
        while (!fall.resting) {
            if (fall.centre.y > 1.0f + glm::length(shape.half_size)) {
                airborne_turn += std::abs(fall.spin.z) * cart_fall_step_seconds;
            }
            fall = step_cart_fall(fall, shape, shipped_fall(), flat);
        }
        if (airborne_turn > 20.0f * glm::pi<float>() &&
            cart_frame_on_wheels(cart_fall_frame(fall, shape), shape, flat)) {
            landed_on_wheels = true;
            break;
        }
    }
    CHECK(landed_on_wheels);
}
