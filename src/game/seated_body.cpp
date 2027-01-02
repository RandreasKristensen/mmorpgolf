#include "game/seated_body.h"

#include "game/address_view.h"
#include "game/body_shape.h"
#include "physics/det_math.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace {
constexpr float hip_side = 0.07f;
constexpr float hip_height = 0.45f;
constexpr float thigh_radius = 0.06f;
constexpr float shoe_radius = 0.05f;
constexpr float thigh_length = 0.24f;
constexpr float shin_length = 0.206f;
constexpr float foot_ahead = 0.27f;
constexpr float neck_height = 0.80f;
constexpr float cap_top = 0.985f;
constexpr float roof_clear_meters = 0.02f;
// The most anyone hunches, enough for the tallest.
constexpr float most_lean_radians = 0.8f;
constexpr float most_tuck = 0.035f;
constexpr int hunch_passes = 24;
// The standard golfer's arms fit the wheel from here: longer arms sit as
// much further back as they are longer, shorter ones forward.
constexpr float arm_length = 0.32f;
// Knees up beside the wheel are spread by this much of how far they rise.
constexpr float knee_spread = 1.5f;

float hunched_cap_top(const float share) {
    return figure_hip_height + (neck_height - figure_hip_height) * det_cos(most_lean_radians * share) +
           cap_top - neck_height - most_tuck * share;
}

// The least of the full hunch that has the cap no higher than `clear`.
float hunch_under(const float clear) {
    if (hunched_cap_top(0.0f) <= clear) { return 0.0f; }
    float over = 0.0f;
    float under = 1.0f;
    for (int pass = 0; pass < hunch_passes; ++pass) {
        const float middle = 0.5f * (over + under);
        (hunched_cap_top(middle) <= clear ? under : over) = middle;
    }
    return under;
}

glm::vec3 turned(const glm::vec3& local, const float twist) {
    const float c = det_cos(twist);
    const float s = det_sin(twist);
    return glm::vec3(local.x * c + local.z * s, local.y, -local.x * s + local.z * c);
}
}

seated_posture posture_seated(const float scale, const game_tuning& game) {
    const cart_tuning& tuning = game.cart;
    const float standard = standard_height_meters(game);
    const float h = std::max(0.01f, scale * standard);
    seated_posture posture;
    posture.rise = tuning.seat_height_meters / h + thigh_radius - hip_height;
    posture.back = (h - standard) * arm_length / h;
    const float hunch = hunch_under((tuning.roof_underside_meters - roof_clear_meters) / h - posture.rise);
    posture.lean = most_lean_radians * hunch;
    posture.tuck = most_tuck * hunch;

    // The foot on the floor, no further ahead than the footwell. The knee
    // where the leg bends up to it; a leg too short hangs off the cushion.
    posture.hip = glm::vec3(hip_side, hip_height + posture.rise, -posture.back);
    const float down = posture.hip.y - (tuning.floor_height_meters / h + shoe_radius);
    const float ahead = std::min(foot_ahead, tuning.footwell_meters / h) + posture.back;
    const float reach = std::sqrt(down * down + ahead * ahead);
    const float along = (thigh_length * thigh_length + reach * reach - shin_length * shin_length) / (2.0f * reach);
    const float out = std::sqrt(std::max(0.0f, thigh_length * thigh_length - along * along));
    const float knee_rise = (out * ahead - along * down) / reach;
    if (knee_rise >= 0.0f && reach <= thigh_length + shin_length) {
        posture.knee = posture.hip + glm::vec3(knee_spread * knee_rise, knee_rise, (along * ahead + out * down) / reach);
        posture.foot = posture.hip + glm::vec3(0.0f, -down, ahead);
    } else {
        const float hang_ahead = foot_ahead - thigh_length;
        posture.knee = posture.hip + glm::vec3(0.0f, 0.0f, thigh_length);
        posture.foot = posture.knee +
            glm::vec3(0.0f, -std::min(down, std::sqrt(shin_length * shin_length - hang_ahead * hang_ahead)), hang_ahead);
    }
    return posture;
}

glm::vec3 seated_point(const glm::vec3& local, const seated_posture& posture, const float twist) {
    const float c = det_cos(posture.lean);
    const float s = det_sin(posture.lean);
    // The back leans as one from the hips to the neck, the head level on it.
    // The shoulders turn about the leaning spine, so it leans forward still
    // while looking back, never through the seat back.
    const glm::vec3 leant = local.y > neck_height ? glm::vec3(0.0f, neck_height, 0.0f) : turned(local, twist);
    const float up = leant.y - figure_hip_height;
    glm::vec3 at(leant.x, figure_hip_height + up * c - leant.z * s, up * s + leant.z * c);
    if (local.y > neck_height) { at += turned(local, twist) - leant - glm::vec3(0.0f, posture.tuck, 0.0f); }
    return at + glm::vec3(0.0f, posture.rise, -posture.back);
}

glm::vec3 seated_lap_point(const glm::vec3& local, const seated_posture& posture) {
    const float knee_rise = posture.knee.y - posture.hip.y;
    return local + glm::vec3(0.0f, posture.rise + knee_rise * local.z / thigh_length, -posture.back);
}

glm::vec3 seated_eye_offset(const seated_posture& posture, const float twist, const float yaw, const float height) {
    const glm::vec3 eye = seated_point(glm::vec3(0.0f, 1.0f / figure_height_scale, 0.0f), posture, twist) * height;
    const glm::vec3 forward = yaw_direction(yaw);
    return yaw_left(forward) * eye.x + world_up * eye.y + forward * eye.z;
}
