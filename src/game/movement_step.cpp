#include "game/movement_step.h"

#include "game/area_solids.h"
#include "game/cart_toppling.h"
#include "game/play_area.h"
#include "game/player_jump.h"
#include "physics/det_math.h"
#include "physics/flight_model.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

namespace {
constexpr float yaw_steps = 65536.0f;
constexpr float steer_steps = 32767.0f;

solid contact_solid(solid thing, const solid_contact_tuning& contact) {
    thing.restitution = contact.restitution;
    thing.friction = contact.friction;
    return thing;
}

void add_carts(std::vector<solid>& solids, const std::vector<cart_pose>& carts, const game_tuning& tuning) {
    for (const cart_pose& pose : carts) {
        solids.push_back(contact_solid(cart_solid(pose, tuning.cart, tuning.rangefinder.cart_height), tuning.solids.cart));
    }
}

void add_flagsticks(std::vector<solid>& solids, const std::vector<cup>& cups, const std::vector<bool>& flags_in,
                    const game_tuning& tuning) {
    const std::vector<solid> sticks = standing_flagstick_solids(cups, flags_in, tuning);
    solids.insert(solids.end(), sticks.begin(), sticks.end());
}

// `out`'s cart has just gone over: it falls on the ground under it and lies
// where it comes to rest, its way of going over kept for the others to play.
void topple(cart_mover& cart, const cart_world& world) {
    cart.fall = cart_fall_start{cart.pose.position, cart.pose.yaw, cart.motion.velocity, cart.motion.yaw_rate,
                                cart.motion.roll_rate};
    cart.pose = lying_pose(*cart.fall, toppling_world{world.area, world.tuning, world.spec, world.profile});
    cart.motion.velocity = glm::vec2(0.0f);
    cart.motion.yaw_rate = 0.0f;
    cart.motion.roll_rate = 0.0f;
    cart.vertical = vertical_body{cart.pose.position.y, 0.0f, true};
}

bool standing_still(const walker& in, const move_input& input) {
    return input.forward == 0 && input.side == 0 && !input.jump && in.vertical.grounded && in.vertical.speed == 0.0f;
}

// `chain` after a step of `input` begun with `vertical`, before landing:
// strafing in the air counts, a hop taking off on time after enough of it
// adds speed and any other drops it, and on the ground the window runs out.
hop_chain chained(hop_chain chain, const vertical_body& vertical, const move_input& input, const float base_speed,
                  const player_tuning& tuning) {
    const bunny_hop_tuning& hop = tuning.bunny_hop;
    const int turned = static_cast<std::int16_t>(static_cast<std::uint16_t>(input.yaw - chain.yaw));
    chain.yaw = input.yaw;
    if (!vertical.grounded) {
        // Turning left raises the yaw, and a positive side is A, left.
        const int side = std::clamp<int>(input.side, -1, 1);
        chain.strafe_turn += static_cast<float>(turned * side) * (glm::two_pi<float>() / yaw_steps);
        return chain;
    }
    if (input.jump && !input.crouched) {
        const bool on_time = chain.window_left > 0.0f;
        const bool strafed = chain.strafe_turn >= hop.strafe_turn_radians;
        chain.speed = on_time && strafed ? std::min(hop.ceiling, std::max(chain.speed, base_speed) + hop.gain) : 0.0f;
        chain.window_left = 0.0f;
        chain.strafe_turn = 0.0f;
        return chain;
    }
    chain.window_left = std::max(0.0f, chain.window_left - move_step_seconds);
    if (chain.window_left == 0.0f) {
        chain.speed = 0.0f;
        chain.strafe_turn = 0.0f;
    }
    return chain;
}
}

void append_step(std::vector<move_run>& runs, const move_input& input) {
    if (!runs.empty() && !input.jump && !runs.back().input.jump && runs.back().input == input &&
        runs.back().steps < UINT16_MAX) {
        ++runs.back().steps;
        return;
    }
    runs.push_back(move_run{input, 1});
}

std::uint16_t quantise_yaw(const float yaw) {
    const float pi = glm::pi<float>();
    const long step = std::lround((wrap_angle(yaw) + pi) / glm::two_pi<float>() * yaw_steps);
    return static_cast<std::uint16_t>(step & 0xFFFF);
}

float yaw_of(const std::uint16_t yaw) {
    return static_cast<float>(yaw) * (glm::two_pi<float>() / yaw_steps) - glm::pi<float>();
}

std::int16_t quantise_steer(const float steer) {
    return static_cast<std::int16_t>(std::lround(std::clamp(steer, -1.0f, 1.0f) * steer_steps));
}

float steer_of(const std::int16_t steer) {
    return std::clamp(static_cast<float>(steer) / steer_steps, -1.0f, 1.0f);
}

walk_step step_walker(const walker& in, const move_input& input, const walk_world& world) {
    walk_step out{in, false};
    walker& after = out.after;
    after.speed = 0.0f;
    after.move_angle = 0.0f;
    const player_tuning& tuning = world.tuning.player;
    const float forward = static_cast<float>(std::clamp<int>(input.forward, -1, 1));
    const float side = static_cast<float>(std::clamp<int>(input.side, -1, 1));
    float factor = input.run && !input.crouched ? tuning.run_factor : 1.0f;
    if (input.paced && !input.run && !input.jump) {
        factor = std::min(factor, world.tuning.pacing.walk_factor);
    }
    if (input.crouched) {
        factor = std::min(factor, world.tuning.green_read.walk_factor);
        if (input.paced) {
            factor = std::min(factor, world.tuning.pacing.walk_factor);
        }
    }
    const bool stepping = forward != 0.0f || side != 0.0f;
    after.chain = chained(in.chain, in.vertical, input, stepping ? world.walk_speed * factor : 0.0f, tuning);
    // Standing on the ground with nothing pressed, nothing moves.
    if (standing_still(in, input)) {
        after.against_obstacle = false;
        return out;
    }
    if (stepping) {
        const float sign = forward < 0.0f ? -1.0f : 1.0f;
        after.move_angle = det_atan2(side * sign, forward * sign);
        const float speed = std::max(world.walk_speed * factor, after.chain.speed);
        after.speed = speed * sign;
        after.position += yaw_direction(yaw_of(input.yaw) + after.move_angle) * (after.speed * move_step_seconds);
    }
    const body_move moved = move_body(body_obstacles{world.area.solids, world.area.solids_grid, world.moving, solid_mover::walker},
                                      circle_body(tuning.body_radius, 0.0f, tuning.step_up), in.position, after.position);
    const bool walking_on = horizontal_distance(after.position, in.position) > 0.0f;
    out.bumped = moved.touched && walking_on && !in.against_obstacle;
    after.against_obstacle = moved.touched && walking_on;
    after.position = moved.position;
    if (moved.touched && after.speed != 0.0f) {
        // Pushing into something is no walking: others carry on what I do.
        after.speed = std::copysign(horizontal_distance(after.position, in.position) / move_step_seconds, after.speed);
    }
    const vertical_body taking_off = input.jump && !input.crouched ? hopped(in.vertical, tuning) : in.vertical;
    after.vertical = settle_on_foot(taking_off, after.position.y, terrain_height(world.area, after.position, world.profile),
                                    tuning, move_step_seconds);
    after.position.y = after.vertical.y;
    if (!in.vertical.grounded && after.vertical.grounded) {
        after.chain.window_left = tuning.bunny_hop.landing_window_seconds;
    }
    return out;
}

std::vector<solid> walker_obstacles(const std::vector<cart_pose>& carts, const std::vector<cup>& cups,
                                    const std::vector<bool>& flags_in, const game_tuning& tuning,
                                    const std::vector<fallen_body>& bodies) {
    std::vector<solid> solids;
    add_carts(solids, carts, tuning);
    for (const solid& lying : body_solids(bodies, tuning)) {
        solids.push_back(lying);
    }
    add_flagsticks(solids, cups, flags_in, tuning);
    return solids;
}

cart_ground cart_ground_under(const cart_pose& pose, const cart_world& world) {
    const game_tuning& tuning = world.tuning;
    cart_ground ground = cart_ground_at(world.area, tuning, world.wetness, pose.position, world.profile);
    const glm::vec3 forward = yaw_direction(pose.yaw);
    const glm::vec3 left(forward.z, 0.0f, -forward.x);
    const float unit = tuning.scale.meters_per_world_unit;
    const glm::vec3 middle = pose.position + forward * (0.5f * (tuning.cart.body_front - tuning.cart.body_back));
    const glm::vec3 half_base = forward * (0.5f * world.spec.wheelbase_m / unit);
    const glm::vec3 half_track = left * (0.5f * world.spec.track_m / unit);
    float grip = 0.0f;
    float rolling_resistance = 0.0f;
    // front left, front right, rear left, rear right
    glm::vec3 contact[4];
    int next = 0;
    bool left_digs = false;
    bool right_digs = false;
    for (const glm::vec3& wheel : {middle + half_base + half_track, middle + half_base - half_track,
                                   middle - half_base + half_track, middle - half_base - half_track}) {
        const terrain_sample sample = sample_area(world.area, wheel, world.profile);
        const cart_ground under = cart_ground_of(world.area, tuning, world.wetness, wheel, sample);
        grip += 0.25f * under.grip;
        rolling_resistance += 0.25f * under.rolling_resistance;
        // Wheels 0 and 2 are on its left, 1 and 3 on its right.
        (next % 2 == 0 ? left_digs : right_digs) |= under.digs_in_left;
        contact[next++] = glm::vec3(wheel.x, sample.point.y, wheel.z);
    }
    ground.grip = grip;
    ground.rolling_resistance = rolling_resistance;
    ground.digs_in_left = left_digs;
    ground.digs_in_right = right_digs;
    // The body sits on its four wheels: the plane through them, not the slope
    // at one point under its seat, which a ground edge between wheels would kick.
    const glm::vec3 plane = glm::cross(contact[0] - contact[3], contact[1] - contact[2]);
    ground.normal = safe_normalize(plane.y < 0.0f ? -plane : plane, ground.normal);
    return ground;
}

cart_move step_cart_mover(const cart_mover& in, const cart_controls& controls, const cart_world& world) {
    const game_tuning& tuning = world.tuning;
    cart_move out{in, 0.0f};
    cart_mover& cart = out.after;
    cart.fall.reset();
    cart.motion.yaw = cart.pose.yaw;
    const float yaw_before = cart.pose.yaw;
    cart_ground ground = cart_ground_under(cart.pose, world);
    ground.grip *= world.grip_scale;
    ground.on_ground = cart.vertical.grounded;
    const float cart_seconds = move_step_seconds * tuning.cart.time_scale;
    cart.motion = step_cart(cart.motion, controls, ground, world.spec, cart_seconds);
    cart.pose.yaw = cart.motion.yaw;
    if (cart.motion.condition != cart_condition::upright) {
        if (cart_tipped(cart.motion.condition) && in.motion.condition == cart_condition::upright) {
            topple(cart, world);
        }
        return out;
    }
    const glm::vec3 from = cart.pose.position;
    const glm::vec2 travel = cart.motion.velocity * (cart_seconds / tuning.scale.meters_per_world_unit);
    cart.pose.position += glm::vec3(travel.x, 0.0f, travel.y);

    const glm::vec2 velocity_before_contact = cart.motion.velocity;
    // A cart at rest is not pushed: nobody can shove a braked cart, so what overlaps it (a person who
    // stepped up to it) leaves it where it stands.
    const bool at_rest = travel == glm::vec2(0.0f) && cart.pose.yaw == yaw_before;
    body_move moved;
    moved.position = cart.pose.position;
    if (!at_rest) {
        moved = move_body(body_obstacles{world.area.solids, world.area.solids_grid, world.others, solid_mover::cart},
                          cart_body(cart.pose, tuning.cart), from, cart.pose.position);
    }
    cart.against_obstacle = moved.touched;
    cart.pose.position = moved.position;
    // Into what it met it bounces back; along it, it scrapes.
    const float into = -glm::dot(cart.motion.velocity, moved.normal);
    if (into > 0.0f) {
        out.crash_speed = into;
        const glm::vec2 along = cart.motion.velocity + moved.normal * into;
        cart.motion.velocity = moved.normal * (into * moved.restitution) + along * (1.0f - tuning.cart.scrape_friction);
        cart.motion = cart_contact_trip(cart.motion, velocity_before_contact, world.spec);
        if (cart_tipped(cart.motion.condition)) {
            topple(cart, world);
            return out;
        }
    }

    const float gravity = gravity_meters_per_second2 / tuning.scale.meters_per_world_unit;
    vertical_body body = cart.vertical;
    body.y = cart.pose.position.y;
    cart.vertical = settle_vertical(body, terrain_height(world.area, cart.pose.position, world.profile), tuning.cart.step_up,
                                    gravity, move_step_seconds);
    cart.pose.position.y = cart.vertical.y;
    return out;
}

std::vector<solid> cart_obstacles_of(const std::vector<cart_pose>& carts, const std::vector<glm::vec3>& people,
                                     const std::vector<cup>& cups, const std::vector<bool>& flags_in,
                                     const game_tuning& tuning, const std::vector<fallen_body>& bodies) {
    std::vector<solid> solids;
    add_carts(solids, carts, tuning);
    for (const solid& lying : body_solids(bodies, tuning)) {
        solids.push_back(lying);
    }
    for (const glm::vec3& feet : people) {
        solid person;
        person.kind = solid_kind::person;
        person.base = feet;
        person.radius = tuning.player.body_radius;
        person.height = tuning.rangefinder.person_height;
        person.stops_cart = true;
        solids.push_back(contact_solid(person, tuning.solids.person));
    }
    add_flagsticks(solids, cups, flags_in, tuning);
    return solids;
}

ground_body cart_body(const cart_pose& pose, const cart_tuning& tuning) {
    const glm::vec3 forward = yaw_direction(pose.yaw);
    return box_body(glm::vec2(forward.x, forward.z), 0.5f * (tuning.body_front + tuning.body_back), tuning.body_half_width,
                    0.5f * (tuning.body_front - tuning.body_back), tuning.scrape_friction, tuning.step_up);
}

cart_spec effective_cart_spec(cart_spec spec, const std::vector<active_effect>& effects, const std::int64_t now_ms) {
    spec.top_speed_mps = effective_value(spec.top_speed_mps, effect_target_cart_top_speed, effects, now_ms);
    spec.max_drive_force_n = effective_value(spec.max_drive_force_n, effect_target_cart_uphill, effects, now_ms);
    return spec;
}

float cart_grip_scale(const std::vector<active_effect>& effects, const std::int64_t now_ms) {
    return effective_value(1.0f, effect_target_cart_drift, effects, now_ms);
}
