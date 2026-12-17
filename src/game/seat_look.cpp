#include "game/seat_look.h"

#include "physics/vector_math.h"

#include <algorithm>

#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

namespace {
float smooth(const float t) {
    const float x = clamp01(t);
    return x * x * (3.0f - 2.0f * x);
}
}

int wanted_seat_look_side(const seat_look& look, const float head_yaw, const seat_look_tuning& tuning) {
    const float back = glm::radians(tuning.back_degrees);
    const float forward = glm::radians(tuning.forward_degrees);
    const float yaw = wrap_angle(head_yaw);
    if (look.side == 0) {
        return std::abs(yaw) >= back ? (yaw > 0.0f ? 1 : -1) : 0;
    }
    // The view's angle from straight ahead round the shoulder looked over,
    // continuing past directly behind (pi) rather than wrapping there.
    const float two_pi = glm::two_pi<float>();
    float around = static_cast<float>(look.side) * yaw;
    if (around < 0.0f) { around += two_pi; }
    if (around < forward) { return 0; }
    if (around <= glm::pi<float>() + glm::radians(tuning.cross_degrees)) { return look.side; }
    if (around <= two_pi - back) { return -look.side; }
    return 0;
}

seat_look step_seat_look(const seat_look& look, const float head_yaw, const float dt, const seat_look_tuning& tuning) {
    const int wanted = wanted_seat_look_side(look, head_yaw, tuning);
    seat_look next = look;
    if (next.side == 0) { next.side = wanted; }
    if (next.side == 0) { return seat_look{}; }
    const float seconds = next.progress < 0.5f ? tuning.turn_seconds : tuning.plant_seconds;
    const float change = seconds > 0.0f ? 0.5f * dt / seconds : 1.0f;
    if (wanted == next.side) {
        next.progress = std::min(1.0f, next.progress + change);
        return next;
    }
    // Let go before anything else: back to sat forward, then the wanted side.
    next.progress -= change;
    if (next.progress <= 0.0f) { next = seat_look{wanted, 0.0f}; }
    return next;
}

seat_look_pose seat_look_pose_at(const seat_look& look, const seat_look_tuning& tuning) {
    if (look.side == 0) { return {}; }
    const float turned = clamp01(look.progress / 0.5f);
    seat_look_pose pose;
    pose.side = look.side;
    pose.twist = static_cast<float>(look.side) * glm::radians(tuning.twist_degrees) * smooth(turned);
    pose.lift = smooth(turned);
    pose.plant = smooth((look.progress - 0.5f) / 0.5f);
    return pose;
}
