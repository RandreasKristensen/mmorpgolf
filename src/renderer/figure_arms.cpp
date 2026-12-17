#include "renderer/figure_arms.h"

#include "physics/vector_math.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/swing_pose.h"

#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace {
// Looking back, the hand's way from where it was to the seat back (figure
// fractions): up and back past the turned shoulder, then across behind the
// body over the seat back's top this far above where the wrist rests, then
// down onto it, half open.
const glm::vec3 look_back_beside(0.08f, 0.10f, -0.10f);
constexpr float look_back_clear = 0.06f;
constexpr float look_back_grip = 0.3f;

glm::vec3 mirrored(const glm::vec3& left) {
    return glm::vec3(-left.x, left.y, left.z);
}

// A point in a figure's frame (x left, y up, z forward, fractions of its
// height `h`), in the world.
struct body_frame {
    glm::vec3 feet{0.0f};
    glm::vec3 forward{0.0f};
    glm::vec3 left{0.0f};
    float h = 0.0f;
    glm::vec3 direction(const glm::vec3& local) const {
        return left * local.x + world_up * local.y + forward * local.z;
    }
    glm::vec3 world(const glm::vec3& local) const {
        return feet + direction(local) * h;
    }
};

// `local` turned `twist` radians about the figure's upright (left positive).
glm::vec3 twisted(const glm::vec3& local, const float twist) {
    const float c = std::cos(twist);
    const float s = std::sin(twist);
    return glm::vec3(local.x * c + local.z * s, local.y, -local.x * s + local.z * c);
}

figure_arm straight_arm(const glm::vec3& shoulder, const glm::vec3& hand, const glm::vec3& palm, const float grip) {
    return figure_arm{shoulder, 0.5f * (shoulder + hand), hand, false, false, palm, grip};
}

figure_arm bent_arm(const glm::vec3& shoulder, const glm::vec3& elbow, const glm::vec3& wrist, const glm::vec3& palm,
                    const float grip) {
    return figure_arm{shoulder, elbow, wrist, true, false, palm, grip};
}

glm::vec3 curve(const glm::vec3& from, const glm::vec3& via, const glm::vec3& to, const float t) {
    const float u = 1.0f - t;
    return u * u * from + 2.0f * u * t * via + t * t * to;
}

// Sat in a cart's seat: the hands on the wheel or in the lap, the torso
// turned and one arm going to the seat back while looking back.
std::array<figure_arm, 2> seated_arms(const render_remote_avatar& figure, const body_frame& body) {
    std::array<figure_arm, 2> arms;
    const seat_look_pose& look = figure.look_back;
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
        const bool right = i == 1U;
        const glm::vec3 out = body.direction(glm::vec3(right ? -1.0f : 1.0f, 0.0f, 0.0f));
        const glm::vec3 shoulder = body.world(twisted(right ? mirrored(figure_shoulder) : figure_shoulder, look.twist));
        figure_arm rest;
        if (figure.wheel_hands) {
            // Closed round the rim, the fingers towards the hub and the palm
            // against the rim's near side: the hand turns with the wheel.
            const glm::vec3 wrist = (*figure.wheel_hands)[i];
            rest = bent_arm(shoulder, figure_elbow(shoulder, wrist, out - world_up, body.h), wrist, figure.wheel_away, 1.0f);
            rest.holding = right ? 1.0f - clamp01(figure.hand_off_wheel) : 1.0f;
            rest.fingers = safe_normalize(figure.wheel_hub - wrist, -out);
            rest.palm = safe_normalize(glm::mix(-out, figure.wheel_away, rest.holding), -out);
        } else {
            rest = straight_arm(shoulder, body.world(right ? mirrored(figure_lap_hand) : figure_lap_hand), -out, 1.0f);
        }
        const bool looking = look.side == (right ? -1 : 1) && look.lift > 0.0f && figure.seat_back_wrists;
        if (!looking) {
            arms[i] = rest;
            continue;
        }
        // Up past the shoulder and across behind the body over the seat back,
        // the elbow lifting out and back, then down onto its top: never
        // through the seat or body.
        const glm::vec3 resting = (*figure.seat_back_wrists)[i];
        const glm::vec3 beside = shoulder + body.direction(right ? mirrored(look_back_beside) : look_back_beside) * body.h;
        const glm::vec3 clear = resting + world_up * (look_back_clear * body.h);
        const glm::vec3 wrist = glm::mix(curve(rest.wrist, beside, clear, look.lift), resting, look.plant);
        // Lifted, the elbow is up and back; planted, back on the arm's side
        // and level, so the forearm lies along the seat back's top.
        const glm::vec3 lifted_out = out + 0.5f * world_up - 0.5f * body.forward;
        const glm::vec3 planted_out = out - 0.8f * body.forward;
        const glm::vec3 elbow_out =
            safe_normalize(glm::mix(glm::mix(out - world_up, lifted_out, look.lift), planted_out, look.plant), out);
        arms[i] = bent_arm(shoulder, figure_elbow(shoulder, wrist, elbow_out, body.h), wrist,
            safe_normalize(glm::mix(rest.palm, -world_up, look.lift), -world_up), glm::mix(rest.grip, look_back_grip, look.lift));
        arms[i].holding = rest.holding * (1.0f - look.lift);
        arms[i].fingers = rest.fingers;
    }
    return arms;
}
}

std::array<figure_arm, 2> figure_arms(const render_remote_avatar& figure, const float eye_height, const float ball_radius,
                                      const bool with_watch) {
    const float h = eye_height * figure_height_scale;
    const float drop = figure.seated ? 0.0f : figure_crouch_drop * clamp01(figure.crouch);
    const glm::vec3 forward = yaw_direction(figure.yaw);
    const body_frame body{figure.position - world_up * (drop * h), forward, yaw_left(forward), h};
    const auto side = [](const bool right, const glm::vec3& left) { return right ? mirrored(left) : left; };
    const auto hanging = [&](const bool right) {
        return straight_arm(body.world(side(right, figure_shoulder)), body.world(side(right, figure_hanging_hand)),
            body.direction(glm::vec3(right ? 1.0f : -1.0f, 0.0f, 0.0f)), 1.0f);
    };
    std::array<figure_arm, 2> arms{hanging(false), hanging(true)};
    bool watch_may_rise = true;
    if (figure.seated) {
        arms = seated_arms(figure, body);
    } else if (figure.dap) {
        // The right hand out to the partner's, the left hanging.
        arms[1] = figure_arm{figure.dap->shoulder, figure.dap->elbow, figure.dap->wrist, true, true, figure.dap->facing, 0.0f};
        watch_may_rise = !(figure.watch && figure.watch->right);
    } else if (figure.reach) {
        // The golfer's hand out to it, the other hanging.
        figure_arm& reaching = arms[figure.left_handed ? 0U : 1U];
        reaching = straight_arm(reaching.shoulder, *figure.reach, reaching.palm, 1.0f);
    } else if (figure.push) {
        // Both hands out from the leaning shoulders, open on the cart.
        for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
            const glm::vec3 shoulder = bent_at_hips(side(i == 1U, figure_shoulder), figure_push_bend_radians);
            arms[i] = straight_arm(body.world(shoulder), body.world(shoulder + figure_push_reach), forward, 0.0f);
        }
        watch_may_rise = false;
    } else if (figure.swing) {
        const auto posed = swing_arms_at(figure.position, figure.yaw, *figure.swing, eye_height, ball_radius);
        for (std::size_t i = 0; i < posed.size(); ++i) {
            arms[i] = figure_arm{posed[i].shoulder, posed[i].elbow, posed[i].wrist, true, true, glm::vec3(0.0f), 1.0f};
        }
    }
    if (with_watch && watch_may_rise && figure.watch && figure.watch->raised > 0.0f) {
        const dap_hand_pose& hand = figure.watch->hand;
        arms[figure.watch->right ? 1U : 0U] = figure_arm{hand.shoulder, hand.elbow, hand.wrist, true, true, hand.facing, 1.0f};
    }
    return arms;
}

std::array<std::optional<dap_hand_pose>, 2> figure_hands(const render_remote_avatar& figure, const float eye_height,
                                                         const float ball_radius, const dap_hand_size& size) {
    std::array<std::optional<dap_hand_pose>, 2> hands;
    const std::array<figure_arm, 2> arms = figure_arms(figure, eye_height, ball_radius);
    const float radius = figure_arm_radius * eye_height * figure_height_scale;
    for (std::size_t i = 0; i < arms.size(); ++i) {
        const figure_arm& arm = arms[i];
        if (arm.hand_elsewhere) { continue; }
        const glm::vec3 along = safe_normalize(arm.wrist - arm.elbow, -world_up);
        const glm::vec3 to_hand =
            arm.holding > 0.0f ? safe_normalize(glm::mix(along, arm.fingers, arm.holding), along) : along;
        // Holding a bar, the palm centres on it and the wrist sits back from it.
        const glm::vec3 wrist = arm.wrist - to_hand * (0.5f * size.palm.y * arm.holding);
        const glm::vec3 across = safe_normalize(glm::cross(to_hand, world_up), yaw_left(yaw_direction(figure.yaw)));
        const glm::vec3 facing = safe_normalize(arm.palm - to_hand * glm::dot(arm.palm, to_hand), across);
        // The blocks are a right hand's (dap_pose.h): a left hand's thumb is on the other side.
        const glm::vec3 thumb = glm::cross(to_hand, facing) * (i == 1U ? 1.0f : -1.0f);
        hands[i] = dap_hand_pose{arm.shoulder, arm.elbow, wrist, wrist + to_hand * (0.5f * size.palm.y), to_hand,
            facing, thumb, arm.grip, figure.yaw, radius, size};
    }
    return hands;
}
