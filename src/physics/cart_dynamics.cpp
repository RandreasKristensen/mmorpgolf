#include "physics/cart_dynamics.h"

#include "physics/cart_fall.h"
#include "physics/det_math.h"
#include "physics/flight_model.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {
// Slower than this it counts as standing.
constexpr float still_speed = 0.05f;

glm::vec2 heading(const float yaw) {
    return glm::vec2(det_sin(yaw), det_cos(yaw));
}

glm::vec2 left_of(const float yaw) {
    return glm::vec2(det_cos(yaw), -det_sin(yaw));
}

float sign_of(const float value) {
    return value < 0.0f ? -1.0f : 1.0f;
}

// The sine and cosine of a slope rising `rise` per metre.
struct slope {
    float sine = 0.0f;
    float cosine = 1.0f;
};

slope slope_of(const float rise) {
    const float length = std::sqrt(1.0f + rise * rise);
    return slope{rise / length, 1.0f / length};
}

cart_motion stopped(cart_motion motion) {
    motion.velocity = glm::vec2(0.0f);
    motion.yaw_rate = 0.0f;
    motion.lift_seconds = 0.0f;
    motion.load = 0.0f;
    motion.roll_rate = 0.0f;
    return motion;
}

// `motion` gone over, turning at `roll_rate` (positive: to its left side),
// still going as it was.
cart_motion tipped_over(cart_motion motion, const float roll_rate) {
    motion.condition = cart_condition::tipped;
    motion.roll_rate = roll_rate;
    motion.lift_seconds = 0.0f;
    motion.load = 0.0f;
    return motion;
}

// Its speed along its heading after `dt`, and the share of the motor's force it drove with.
struct along_heading {
    float speed = 0.0f;
    float load = 0.0f;
};

along_heading drive_along(const float speed, const cart_controls& controls, const float gravity_along, const float resistance,
                          const cart_spec& spec, const float dt) {
    const float throttle = std::clamp(controls.throttle, -1.0f, 1.0f);
    const float mass = std::max(spec.mass_kg, 1.0f);
    const float most_force = std::min(spec.max_drive_force_n, spec.motor_power_w / std::max(std::abs(speed), still_speed));
    const bool driving_forward = throttle > 0.0f && speed > -still_speed;
    const bool driving_back = throttle < 0.0f && speed < still_speed;
    const bool pushed_by_hand = controls.push_n != 0.0f;
    float force = 0.0f;
    if (driving_forward) {
        force = most_force * throttle;
    } else if (driving_back) {
        force = most_force * spec.reverse_share * throttle;
    } else if (pushed_by_hand) {
        force = 0.0f;  // its brake off, rolling free
    } else if (std::abs(speed) < still_speed) {
        return along_heading{};  // held standing
    } else {
        force = -sign_of(speed) * spec.max_drive_force_n;  // braking
    }
    const float pushed = (force + controls.push_n) / mass + gravity_along;
    along_heading out;
    out.load = driving_forward || driving_back ? std::abs(force) / std::max(spec.max_drive_force_n, 1.0f) : 0.0f;
    // Rolling resistance against the way it rolls, or holding it standing
    // while it is the stronger.
    if (std::abs(speed) < still_speed && std::abs(pushed) <= resistance) {
        return out;
    }
    const float rolling = std::abs(speed) >= still_speed ? sign_of(speed) : sign_of(pushed);
    out.speed = speed + (pushed - rolling * resistance) * dt;
    if (out.speed * rolling < 0.0f) {
        out.speed = 0.0f;  // stopped this step; the next starts from standing
    }
    if (!driving_forward && !driving_back && !pushed_by_hand && out.speed * speed < 0.0f) {
        out.speed = 0.0f;  // the brake stops it, never backs it
    }
    // The governor, either way.
    out.speed = std::clamp(out.speed, -spec.top_speed_mps * spec.reverse_share, spec.top_speed_mps);
    return out;
}
}

float cart_forward_speed(const cart_motion& motion) {
    return glm::dot(motion.velocity, heading(motion.yaw));
}

cart_motion cart_contact_trip(const cart_motion& after, const glm::vec2& velocity_before, const cart_spec& spec) {
    const glm::vec2 left = left_of(after.yaw);
    const float sliding = glm::dot(velocity_before, left);
    const float arrested = std::clamp(sign_of(sliding) * (sliding - glm::dot(after.velocity, left)), 0.0f, std::abs(sliding));
    if (after.condition != cart_condition::upright || arrested <= cart_critical_sliding_speed(spec)) {
        return after;
    }
    return tipped_over(after, sign_of(sliding) * cart_trip_roll_rate(spec, arrested));
}

float cart_stability(const cart_spec& spec) {
    return spec.track_m / (2.0f * std::max(spec.cg_height_m, 0.01f));
}

cart_motion step_cart(const cart_motion& in, const cart_controls& controls, const cart_ground& ground, const cart_spec& spec,
                      const float dt) {
    if (in.condition != cart_condition::upright) {
        return stopped(in);
    }
    if (ground.immersion > spec.wade_depth_m) {
        cart_motion sunk = stopped(in);
        sunk.condition = cart_condition::sunk;
        return sunk;
    }
    cart_motion out = in;
    out.load = 0.0f;
    if (!ground.on_ground) {
        out.yaw_rate = 0.0f;  // in the air it flies on as it left
        return out;
    }
    const float g = gravity_meters_per_second2;
    const glm::vec3 normal = ground_normal(ground.normal);
    const glm::vec2 forward = heading(in.yaw);
    const glm::vec2 left = left_of(in.yaw);
    const glm::vec2 rise = -glm::vec2(normal.x, normal.z) / std::max(normal.y, 0.05f);
    const slope ahead = slope_of(glm::dot(rise, forward));
    const slope side = slope_of(glm::dot(rise, left));  // rising to the left

    const along_heading along = drive_along(glm::dot(in.velocity, forward), controls, -g * ahead.sine,
                                            ground.rolling_resistance * g * ahead.cosine, spec, dt);
    const float speed = along.speed;
    out.load = along.load;

    // The steering asks for a turn; the tyres give it as far as their grip goes.
    const float grip = std::max(ground.grip, 0.0f) * g * side.cosine;
    const float wheels = std::clamp(controls.steer, -1.0f, 1.0f) * glm::radians(spec.max_steer_degrees);
    float yaw_rate = speed * det_sin(wheels) / det_cos(wheels) / std::max(spec.wheelbase_m, 0.1f);
    const float turning = std::abs(yaw_rate * speed);
    if (turning > grip) {
        yaw_rate *= grip / turning;
    }

    // Sideways, the slope pulls it down and its turn has it drift outwards
    // unless the ground gives the side force for both; the tyres hold it up to
    // their grip, and past it it slides.
    float sideways = glm::dot(in.velocity, left) - (g * side.sine + yaw_rate * speed) * dt;
    const float hold = grip * dt;
    sideways = std::abs(sideways) <= hold ? 0.0f : sideways - sign_of(sideways) * hold;

    // Sliding sideways faster than its critical sliding speed onto ground its
    // wheels on that side dig into, it trips.
    if (std::abs(sideways) > cart_critical_sliding_speed(spec) && (sideways > 0.0f ? ground.digs_in_left : ground.digs_in_right)) {
        // Its sideways speed turns it over at the wheels; what it had along its heading it keeps.
        cart_motion tripped = tipped_over(out, sign_of(sideways) * cart_trip_roll_rate(spec, std::abs(sideways)));
        tripped.velocity = heading(in.yaw) * speed;
        return tripped;
    }

    // The turn pulls it outwards (to the right turning left) and the slope
    // downhill, but the ground can push back no harder than the tyres' grip:
    // past it the cart slides, and only what the ground does push can lift its
    // uphill wheels, together past its stability.
    const float pull_right = std::clamp(yaw_rate * speed + g * side.sine, -grip, grip);
    if (std::abs(pull_right) > cart_stability(spec) * g * side.cosine) {
        out.lift_seconds = in.lift_seconds + dt;
    } else {
        out.lift_seconds = 0.0f;
    }
    if (out.lift_seconds >= spec.tip_seconds) {
        return tipped_over(out, (pull_right > 0.0f ? -1.0f : 1.0f) * cart_tip_roll_rate(spec));
    }

    out.yaw = wrap_angle(in.yaw + yaw_rate * dt);
    out.yaw_rate = yaw_rate;
    out.velocity = heading(out.yaw) * speed + left_of(out.yaw) * sideways;
    return out;
}
