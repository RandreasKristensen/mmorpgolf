#include "physics/cart_fall.h"

#include "physics/det_math.h"
#include "physics/flight_model.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>

namespace {
constexpr float gravity = gravity_meters_per_second2;
// Over its tipping point by this share of the speed that just reaches it.
constexpr float start_margin = 1.15f;
// Passes of the contact solver, and how far apart the ground's height is
// sampled to find its slope under a corner.
constexpr int solver_passes = 4;
constexpr float slope_probe = 0.3f;

// From the line it turns about to its centre of gravity: half the track
// across, the cg height up.
float lever(const cart_spec& spec) {
    const float across = 0.5f * spec.track_m;
    return std::sqrt(across * across + spec.cg_height_m * spec.cg_height_m);
}

// The angle past which its centre is over that line.
float tipping_angle(const cart_spec& spec) {
    return det_atan2(0.5f * spec.track_m, spec.cg_height_m);
}

// Its turning inertia about that line, over its mass: its centre's, and a
// box the track wide and twice the cg height tall turning about its middle.
float inertia_per_mass(const cart_spec& spec) {
    const float l = lever(spec);
    const float height = 2.0f * spec.cg_height_m;
    return l * l + (spec.track_m * spec.track_m + height * height) / 12.0f;
}

glm::quat normalised(const glm::quat& q) {
    const float length = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    return glm::quat(q.w / length, q.x / length, q.y / length, q.z / length);
}

glm::mat3 inverse_inertia_in_world(const glm::mat3& turn, const cart_fall_shape& shape) {
    const glm::vec3 h = shape.half_size;
    const float third = shape.mass_kg / 3.0f;
    glm::mat3 inverse(0.0f);
    inverse[0][0] = 1.0f / (third * (h.y * h.y + h.z * h.z));
    inverse[1][1] = 1.0f / (third * (h.x * h.x + h.z * h.z));
    inverse[2][2] = 1.0f / (third * (h.x * h.x + h.y * h.y));
    return turn * inverse * glm::transpose(turn);
}

// The box's eight corners from its middle, in its own frame.
glm::vec3 corner_of(const std::size_t index, const cart_fall_shape& shape) {
    return glm::vec3((index & 1U) != 0U ? shape.half_size.x : -shape.half_size.x,
                     (index & 2U) != 0U ? shape.half_size.y : -shape.half_size.y,
                     (index & 4U) != 0U ? shape.half_size.z : -shape.half_size.z);
}

// A corner that has gone into the ground.
struct contact {
    glm::vec3 arm{0.0f};  // from the box's middle
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float depth = 0.0f;
    float bounce = 0.0f;  // the speed it leaves at
    float pushed = 0.0f;  // the normal impulse so far
    float dragged = 0.0f;  // the friction impulse so far
    bool first = true;
};

glm::vec3 ground_normal_at(const ground_height_at& ground, const glm::vec3& at, const float height) {
    const float along_x = (ground(at.x + slope_probe, at.z) - height) / slope_probe;
    const float along_z = (ground(at.x, at.z + slope_probe) - height) / slope_probe;
    const glm::vec3 up(-along_x, 1.0f, -along_z);
    return up / glm::length(up);
}

// The impulse's effect on a corner along `direction`: 1 / the mass it moves with.
float corner_stiffness(const glm::vec3& arm, const glm::vec3& direction, const glm::mat3& inverse, const float mass) {
    return 1.0f / mass + glm::dot(direction, glm::cross(inverse * glm::cross(arm, direction), arm));
}

void push(cart_fall& fall, const glm::vec3& arm, const glm::vec3& impulse, const glm::mat3& inverse, const float mass) {
    fall.velocity += impulse / mass;
    fall.spin += inverse * glm::cross(arm, impulse);
}

glm::vec3 corner_velocity(const cart_fall& fall, const glm::vec3& arm) {
    return fall.velocity + glm::cross(fall.spin, arm);
}

// The lowest a corner is over the ground, straight above it.
float lowest_gap(const cart_fall& fall, const cart_fall_shape& shape, const ground_height_at& ground) {
    const glm::mat3 turn = glm::mat3_cast(fall.orientation);
    float lowest = 1.0e9f;
    for (std::size_t i = 0; i < 8; ++i) {
        const glm::vec3 point = fall.centre + turn * corner_of(i, shape);
        lowest = std::min(lowest, point.y - ground(point.x, point.z));
    }
    return lowest;
}
}

float cart_critical_sliding_speed(const cart_spec& spec) {
    const float rise = lever(spec) - spec.cg_height_m;
    return std::sqrt(2.0f * gravity * rise * inertia_per_mass(spec)) / std::max(spec.cg_height_m, 0.01f);
}

float cart_tip_roll_rate(const cart_spec& spec) {
    const float rise = lever(spec) * (1.0f - det_cos(tipping_angle(spec)));
    return start_margin * std::sqrt(2.0f * gravity * rise / inertia_per_mass(spec));
}

float cart_trip_roll_rate(const cart_spec& spec, const float speed) {
    return speed * spec.cg_height_m / inertia_per_mass(spec);
}

cart_fall_shape cart_fall_shape_of(const cart_spec& spec, const float body_front, const float body_back) {
    cart_fall_shape shape;
    shape.mass_kg = std::max(spec.mass_kg, 1.0f);
    shape.half_size = glm::vec3(0.5f * spec.track_m, spec.cg_height_m, 0.5f * (body_front + body_back));
    shape.centre_ahead = 0.5f * (body_front - body_back);
    return shape;
}

float orientation_yaw(const glm::quat& orientation) {
    const glm::vec3 front = glm::mat3_cast(orientation)[2];
    return det_atan2(front.x, front.z);
}

cart_fall begin_cart_fall(const cart_fall_start& start, const cart_fall_shape& shape, const ground_height_at& ground) {
    // Standing as its wheels sit: the plane through their four contacts.
    const glm::vec3 ahead(det_sin(start.yaw), 0.0f, det_cos(start.yaw));
    const glm::vec3 left(ahead.z, 0.0f, -ahead.x);
    const auto wheel = [&](const float side, const float end) {
        glm::vec3 at = start.origin + left * (side * shape.half_size.x) + ahead * (shape.centre_ahead + end * shape.half_size.z);
        at.y = ground(at.x, at.z);
        return at;
    };
    const glm::vec3 plane = glm::cross(wheel(1.0f, 1.0f) - wheel(-1.0f, -1.0f), wheel(-1.0f, 1.0f) - wheel(1.0f, -1.0f));
    const glm::vec3 up = glm::normalize(plane.y < 0.0f ? -plane : plane);
    const glm::vec3 front = glm::normalize(ahead - up * glm::dot(ahead, up));
    const glm::vec3 across = glm::cross(up, front);

    cart_fall fall;
    fall.orientation = normalised(glm::quat_cast(glm::mat3(across, up, front)));
    const glm::mat3 turn = glm::mat3_cast(fall.orientation);
    fall.centre = start.origin + turn * glm::vec3(0.0f, shape.half_size.y, shape.centre_ahead);
    fall.velocity = glm::vec3(start.velocity.x, 0.0f, start.velocity.y);
    fall.spin = glm::vec3(0.0f, start.yaw_rate, 0.0f);
    if (start.roll_rate != 0.0f) {
        // Turning about the bottom edge on the side it goes over to.
        const float side = start.roll_rate > 0.0f ? 1.0f : -1.0f;
        const glm::vec3 edge = fall.centre + turn * glm::vec3(side * shape.half_size.x, -shape.half_size.y, 0.0f);
        const glm::vec3 roll = -start.roll_rate * glm::vec3(turn[2]);
        fall.velocity += glm::cross(roll, fall.centre - edge);
        fall.spin += roll;
    }
    return fall;
}

cart_fall step_cart_fall(const cart_fall& in, const cart_fall_shape& shape, const cart_fall_tuning& tuning,
                         const ground_height_at& ground) {
    if (in.resting) {
        return in;
    }
    const float dt = cart_fall_step_seconds;
    cart_fall out = in;
    out.velocity.y -= gravity * dt;
    out.centre += out.velocity * dt;
    const glm::quat spin(0.0f, out.spin.x, out.spin.y, out.spin.z);
    const glm::quat turned = out.orientation + (spin * out.orientation) * (0.5f * dt);
    out.orientation = normalised(turned);
    out.seconds += dt;

    const glm::mat3 turn = glm::mat3_cast(out.orientation);
    const glm::mat3 inverse = inverse_inertia_in_world(turn, shape);
    std::array<contact, 8> touching;
    std::size_t touches = 0;
    float deepest = 0.0f;
    for (std::size_t i = 0; i < 8; ++i) {
        const glm::vec3 arm = turn * corner_of(i, shape);
        const glm::vec3 point = out.centre + arm;
        const float height = ground(point.x, point.z);
        if (point.y >= height) {
            continue;
        }
        contact& c = touching[touches++];
        c.arm = arm;
        c.depth = height - point.y;
        c.normal = ground_normal_at(ground, point, height);
        deepest = std::max(deepest, c.depth);
    }
    // Out of the ground first, then what each corner does against it.
    out.centre.y += deepest;
    for (int pass = 0; pass < solver_passes; ++pass) {
        for (std::size_t i = 0; i < touches; ++i) {
            contact& c = touching[i];
            const float coming = glm::dot(corner_velocity(out, c.arm), c.normal);
            if (c.first) {
                c.bounce = coming < -tuning.rest_speed ? -tuning.restitution * coming : 0.0f;
                c.first = false;
            }
            const float stiffness = corner_stiffness(c.arm, c.normal, inverse, shape.mass_kg);
            const float wanted = c.pushed + (c.bounce - coming) / stiffness;
            const float impulse = std::max(wanted, 0.0f) - c.pushed;
            c.pushed += impulse;
            push(out, c.arm, c.normal * impulse, inverse, shape.mass_kg);

            const glm::vec3 velocity = corner_velocity(out, c.arm);
            const glm::vec3 sliding = velocity - c.normal * glm::dot(velocity, c.normal);
            const float slide = glm::length(sliding);
            if (slide > 1.0e-6f) {
                const glm::vec3 along = sliding / slide;
                const float drag = std::min(slide / corner_stiffness(c.arm, along, inverse, shape.mass_kg),
                                            tuning.friction * c.pushed - c.dragged);
                if (drag > 0.0f) {
                    c.dragged += drag;
                    push(out, c.arm, -along * drag, inverse, shape.mass_kg);
                }
            }
        }
    }

    float fastest = 0.0f;
    for (std::size_t i = 0; i < 8; ++i) {
        fastest = std::max(fastest, glm::length(corner_velocity(out, turn * corner_of(i, shape))));
    }
    out.still_seconds = touches > 0 && fastest < tuning.rest_speed ? in.still_seconds + dt : 0.0f;
    out.resting = out.still_seconds >= tuning.rest_seconds || out.seconds >= tuning.max_seconds;
    return out;
}

cart_frame_pose cart_fall_frame(const cart_fall& fall, const cart_fall_shape& shape) {
    cart_frame_pose frame;
    frame.orientation = fall.orientation;
    frame.origin = fall.centre - glm::mat3_cast(fall.orientation) * glm::vec3(0.0f, shape.half_size.y, shape.centre_ahead);
    frame.yaw = orientation_yaw(fall.orientation);
    return frame;
}

bool cart_frame_on_wheels(const cart_frame_pose& frame, const cart_fall_shape& shape, const ground_height_at& ground) {
    const cart_fall standing = begin_cart_fall(cart_fall_start{frame.origin, frame.yaw}, shape, ground);
    const glm::vec3 up = glm::mat3_cast(standing.orientation)[1];
    const glm::mat3 turn = glm::mat3_cast(frame.orientation);
    const float roof = glm::dot(turn[1], up);
    return roof > std::abs(glm::dot(turn[0], up)) && roof > std::abs(glm::dot(turn[2], up));
}

cart_rest cart_fall_rest(const cart_fall_start& start, const cart_fall_shape& shape, const cart_fall_tuning& tuning,
                         const ground_height_at& ground) {
    cart_fall fall = begin_cart_fall(start, shape, ground);
    while (!fall.resting) {
        fall = step_cart_fall(fall, shape, tuning, ground);
    }
    fall.centre.y -= lowest_gap(fall, shape, ground);
    return cart_rest{cart_fall_frame(fall, shape), fall.seconds};
}
