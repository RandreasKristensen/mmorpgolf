#include "renderer/figure_arms.h"

#include "game/seated_body.h"
#include "physics/vector_math.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/swing_pose.h"

#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>

namespace {
// Looking back, the hand on its way to the seat back is first drawn in before
// the chest, relaxed, and carried round as the body turns (the left hand's,
// in the turned torso's frame as fractions of the figure's height, from the
// shoulder); then it arcs out over the seat back's top, at most this far
// above where the wrist rests, and down onto it in one movement, open, and
// settles there, the fingers closing over its back.
const glm::vec3 look_back_carried(-0.04f, -0.07f, 0.10f);
const glm::vec3 look_back_carried_fingers(-0.4f, 0.1f, 0.9f);
const glm::vec3 look_back_carried_facing(-0.9f, -0.3f, 0.3f);
constexpr float look_back_carried_grip = 0.5f;
constexpr float look_back_clear = 0.15f;
constexpr float look_back_landing_grip = 0.15f;
constexpr float look_back_grip = 0.3f;
// How far into the turn the hand is drawn in, and from where it reaches out:
// overlapping, so it never stops between, and even shares of the turn,
// which is already eased.
constexpr float look_back_gathered = 0.55f;
constexpr float look_back_reaching = 0.35f;
// Passes settling a fist on the wheel's rim against its forearm, and
// finding how far back along the rim a hand turned out of reach slides.
constexpr int wheel_fist_passes = 4;
constexpr int wheel_slide_passes = 10;
// How closed a hand is round a cart's roof edge: hooked under it lifting,
// let go turning over through the clean, and pressing.
constexpr float push_under_grip = 0.8f;
constexpr float push_let_go_grip = 0.1f;
constexpr float push_press_grip = 0.4f;

glm::vec3 mirrored(const glm::vec3& left) {
    return glm::vec3(-left.x, left.y, left.z);
}

// 0 before `from`, 1 after `to`, evenly between.
float share(const float from, const float to, const float t) {
    return clamp01((t - from) / (to - from));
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
    figure_arm arm;
    arm.shoulder = shoulder;
    arm.elbow = 0.5f * (shoulder + hand);
    arm.wrist = hand;
    arm.palm = palm;
    arm.grip = grip;
    return arm;
}

figure_arm bent_arm(const glm::vec3& shoulder, const glm::vec3& elbow, const glm::vec3& wrist, const glm::vec3& palm,
                    const float grip) {
    figure_arm arm = straight_arm(shoulder, wrist, palm, grip);
    arm.elbow = elbow;
    arm.bent = true;
    return arm;
}

figure_arm elsewhere_arm(const glm::vec3& shoulder, const glm::vec3& elbow, const glm::vec3& wrist, const glm::vec3& palm) {
    figure_arm arm = bent_arm(shoulder, elbow, wrist, palm, 1.0f);
    arm.hand_elsewhere = true;
    return arm;
}

// The hand's directions made square, the fingers kept; `across` when the palm
// lies along the fingers.
hand_frame squared(const hand_frame& hand, const glm::vec3& across) {
    const glm::vec3 fingers = safe_normalize(hand.fingers, -world_up);
    return {fingers, safe_normalize(hand.facing - fingers * glm::dot(hand.facing, fingers), across)};
}

glm::quat hand_rotation(const hand_frame& hand) {
    const hand_frame square = squared(hand, safe_normalize(glm::cross(hand.fingers, world_up), glm::vec3(1.0f, 0.0f, 0.0f)));
    return glm::quat_cast(glm::mat3(glm::cross(square.fingers, square.facing), square.fingers, square.facing));
}


// `t` of the way from `from` to `to` swung round `centre`: turning about the
// upright `way` round (1 left, -1 right, 0 the short way) while rising and
// reaching evenly, so a hand going round the body passes beside the shoulder
// it hangs from, never under or through it.
glm::vec3 swung(const glm::vec3& centre, const glm::vec3& from, const glm::vec3& to, const float t, const int way) {
    const glm::vec3 a = from - centre;
    const glm::vec3 b = to - centre;
    const float from_length = glm::length(a);
    const float to_length = glm::length(b);
    if (from_length < 1.0e-6f || to_length < 1.0e-6f) { return glm::mix(from, to, t); }
    const float from_turn = std::atan2(a.x, a.z);
    float apart = wrap_angle(std::atan2(b.x, b.z) - from_turn);
    if (apart * static_cast<float>(way) < 0.0f) { apart += static_cast<float>(way) * glm::two_pi<float>(); }
    const float turn = from_turn + apart * t;
    const float rise = glm::mix(std::asin(glm::clamp(a.y / from_length, -1.0f, 1.0f)), std::asin(glm::clamp(b.y / to_length, -1.0f, 1.0f)), t);
    return centre + glm::vec3(std::sin(turn) * std::cos(rise), std::sin(rise), std::cos(turn) * std::cos(rise)) * glm::mix(from_length, to_length, t);
}

// A fist round the rim of `hold`'s wheel where it points `outward` from the
// hub, rolled round the rim as on an axle so the hand stays in line with the
// forearm and the wrist straight as the wheel turns: settled against the arm
// it ends from `shoulder` in a few passes.
struct wheel_fist {
    glm::vec3 wrist{0.0f};
    glm::vec3 elbow{0.0f};
    hand_frame hand;
};
wheel_fist fist_at(const render_wheel_hand& hold, const glm::vec3& outward, const glm::vec3& shoulder, const glm::vec3& elbow_out,
                   const float h) {
    const glm::vec3 rim = hold.hub + outward * hold.wheel_radius;
    // Along the rim, so that across it from the fingers the palm faces the
    // hub when they point away from me.
    const glm::vec3 along_rim = safe_normalize(glm::cross(hold.towards_driver, outward), world_up);
    glm::vec3 fingers = -hold.towards_driver;
    wheel_fist fist;
    for (int pass = 0; pass < wheel_fist_passes; ++pass) {
        fist.hand = {fingers, glm::cross(along_rim, fingers)};
        fist.wrist = rim - fist.hand.facing * hold.fist.out - fingers * hold.fist.back;
        fist.elbow = figure_elbow(shoulder, fist.wrist, elbow_out, h);
        const glm::vec3 forearm = fist.wrist - fist.elbow;
        fingers = safe_normalize(forearm - along_rim * glm::dot(forearm, along_rim), fingers);
    }
    return fist;
}

// The fist where `hold` grips the rim, or, turned further than the arm
// reaches, slid back along the rim towards where it held it straight, to the
// nearest place it reaches: a hand lets the rim slip rather than stretch.
wheel_fist fist_on_rim(const render_wheel_hand& hold, const glm::vec3& shoulder, const glm::vec3& elbow_out, const float h) {
    const float reach = glm::length(figure_hanging_hand - figure_shoulder) * h;
    const wheel_fist held = fist_at(hold, hold.outward, shoulder, elbow_out, h);
    if (glm::length(held.wrist - shoulder) <= reach) { return held; }
    const glm::vec3 turned = glm::cross(hold.outward, hold.straight_outward);
    const float back = std::atan2(glm::dot(turned, hold.towards_driver), glm::dot(hold.outward, hold.straight_outward));
    wheel_fist best = fist_at(hold, hold.straight_outward, shoulder, elbow_out, h);
    float lowest = 0.0f;
    float highest = 1.0f;
    for (int pass = 0; pass < wheel_slide_passes; ++pass) {
        const float middle = 0.5f * (lowest + highest);
        const wheel_fist tried = fist_at(hold, glm::angleAxis(back * middle, hold.towards_driver) * hold.outward, shoulder, elbow_out, h);
        if (glm::length(tried.wrist - shoulder) <= reach) {
            best = tried;
            highest = middle;
        } else {
            lowest = middle;
        }
    }
    return best;
}

// Sat in a cart's seat: the hands on the wheel or in the lap, the torso
// turned and one arm going to the seat back while looking back.
std::array<figure_arm, 2> seated_arms(const render_remote_avatar& figure, const body_frame& body) {
    std::array<figure_arm, 2> arms;
    const seat_look_pose& look = figure.look_back;
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
        const bool right = i == 1U;
        const auto own = [right](const glm::vec3& left) { return right ? mirrored(left) : left; };
        // In the turned torso's frame.
        const auto torso = [&](const glm::vec3& left) { return body.direction(twisted(own(left), look.twist)); };
        // The arm's side of the seat (the lap hand's) and of the turned torso,
        // and the way the elbow bends driving: down and a little out.
        const glm::vec3 out = body.direction(own(glm::vec3(1.0f, 0.0f, 0.0f)));
        const glm::vec3 turned_out = torso(glm::vec3(1.0f, 0.0f, 0.0f));
        const glm::vec3 driving_out = 0.5f * turned_out - world_up;
        const glm::vec3 shoulder = body.world(seated_point(own(figure_shoulder), figure.sitting, look.twist));
        const glm::vec3 lap = body.world(own(seated_lap_point(figure_lap_hand, figure.sitting)));
        figure_arm rest;
        if (figure.wheel_hands) {
            const render_wheel_hand& hold = (*figure.wheel_hands)[i];
            const wheel_fist fist = fist_on_rim(hold, shoulder, driving_out, body.h);
            rest = bent_arm(shoulder, fist.elbow, fist.wrist, fist.hand.facing, 1.0f);
            rest.hand = fist.hand;
            rest.round_bar = 1.0f;
            rest.bend = hold.fist.bend;
            // The right hand lets go for my lap, clear of the radio.
            if (right && figure.hand_off_wheel > 0.0f) {
                const float off = clamp01(figure.hand_off_wheel);
                const glm::vec3 wrist = glm::mix(fist.wrist, lap, off);
                figure_arm letting_go = bent_arm(shoulder, figure_elbow(shoulder, wrist, driving_out, body.h), wrist, -out, 1.0f);
                letting_go.hand = hand_turned(fist.hand, resting_hand(letting_go), off);
                letting_go.round_bar = 1.0f - off;
                letting_go.bend = rest.bend;
                rest = letting_go;
            }
        } else {
            rest = straight_arm(shoulder, lap, -out, 1.0f);
        }
        const bool looking = look.side == (right ? -1 : 1) && look.lift > 0.0f && figure.seat_back_wrists;
        if (!looking) {
            arms[i] = rest;
            continue;
        }
        // Turned round, the seat back is before the chest: the hand reaches
        // in front of it and comes down onto the top, the elbow below it and
        // in front of the chest, never behind the back.
        const float gather = share(0.0f, look_back_gathered, look.lift);
        const float reach = share(look_back_reaching, 1.0f, look.lift);
        const glm::vec3 resting = (*figure.seat_back_wrists)[i];
        const glm::vec3 carried = shoulder + torso(look_back_carried) * body.h;
        const glm::vec3 clear = world_up * (look_back_clear * body.h * std::sin(glm::pi<float>() * reach));
        const glm::vec3 wrist = swung(shoulder, glm::mix(rest.wrist, carried, gather), resting, reach, look.side) + clear;
        // The elbow's way out from the arm at each of those poses, swung from
        // one to the next with the hand so it never crosses the arm: driving,
        // down and out; drawn in and planted, below the hand in front of the
        // chest, never out to the turned torso's side, where the seat back is.
        const auto bend_at = [&](const glm::vec3& at, const glm::vec3& towards) {
            return figure_elbow(shoulder, at, towards, body.h) - 0.5f * (shoulder + at);
        };
        const glm::vec3 driving_bend = rest.bent ? rest.elbow - 0.5f * (shoulder + rest.wrist) : bend_at(rest.wrist, driving_out);
        const glm::vec3 below_in_front = 0.3f * turned_out + 0.6f * torso(glm::vec3(0.0f, 0.0f, 1.0f)) - world_up;
        const glm::vec3 carried_bend = bend_at(carried, below_in_front);
        const glm::vec3 planted_bend = bend_at(resting, below_in_front);
        const glm::vec3 none(0.0f);
        // Going over, the turned shoulder is against the seat back: the elbow
        // leans away from it, towards the cart's front, until the hand lands.
        const glm::vec3 going_over = body.forward * (glm::length(planted_bend) * std::sin(glm::pi<float>() * reach));
        const glm::vec3 elbow_out =
            swung(none, swung(none, driving_bend, carried_bend, gather, 0), planted_bend, reach, look.side) + going_over;
        arms[i] = bent_arm(shoulder, figure_elbow(shoulder, wrist, elbow_out, body.h), wrist, rest.palm,
            glm::mix(glm::mix(glm::mix(rest.grip, look_back_carried_grip, gather), look_back_landing_grip, reach), look_back_grip, look.plant));
        const hand_frame carried_hand{torso(look_back_carried_fingers), torso(look_back_carried_facing)};
        const hand_frame planted_hand{-body.forward, -world_up};
        arms[i].hand = hand_turned(hand_turned(resting_hand(rest), carried_hand, gather), planted_hand, reach);
        arms[i].round_bar = rest.round_bar * (1.0f - gather);
        arms[i].bend = rest.bend;
    }
    return arms;
}
}

hand_frame hand_turned(const hand_frame& from, const hand_frame& to, const float t) {
    const glm::quat turn = glm::slerp(hand_rotation(from), hand_rotation(to), clamp01(t));
    return {turn * glm::vec3(0.0f, 1.0f, 0.0f), turn * glm::vec3(0.0f, 0.0f, 1.0f)};
}

hand_frame relaxed_hand(const hand_frame& hand, const glm::vec3& from_along, const glm::vec3& along) {
    const glm::vec3 from = safe_normalize(from_along, -world_up);
    const glm::vec3 to = safe_normalize(along, from);
    const glm::vec3 axis = glm::cross(from, to);
    const glm::quat carried = glm::angleAxis(std::atan2(glm::length(axis), glm::dot(from, to)),
        safe_normalize(axis, safe_normalize(glm::cross(from, world_up), glm::vec3(1.0f, 0.0f, 0.0f))));
    const glm::vec3 facing = carried * hand.facing;
    return squared({to, facing}, carried * glm::cross(hand.fingers, hand.facing));
}

hand_frame resting_hand(const figure_arm& arm) {
    if (arm.hand) { return *arm.hand; }
    const glm::vec3 along = safe_normalize(arm.wrist - arm.elbow, -world_up);
    return squared({along, arm.palm}, safe_normalize(glm::cross(along, world_up), glm::vec3(1.0f, 0.0f, 0.0f)));
}

hand_frame hand_round(const held_bar& bar, const glm::vec3& palm, const bool right) {
    const glm::vec3 facing = safe_normalize(palm - bar.along * glm::dot(palm, bar.along), palm);
    return {glm::cross(facing, bar.along) * (right ? 1.0f : -1.0f), facing};
}

glm::vec3 held_bar_offset(const held_bar& bar, const glm::vec3& palm, const bool right, const dap_hand_size& size) {
    const hand_frame hand = hand_round(bar, palm, right);
    const fist_round fist = fist_round_bar(bar.radius, size);
    return hand.facing * fist.out + hand.fingers * fist.back;
}

bool compass_held_up(const render_remote_avatar& figure) {
    if (!figure.compass || figure.compass->raised <= 0.0f || figure.push || figure.swing || figure.reach) {
        return false;
    }
    // The dap is the right hand's.
    return !(figure.dap && figure.compass->right);
}

std::array<figure_arm, 2> figure_arms(const render_remote_avatar& figure, const float eye_height, const float ball_radius,
                                      const bool with_watch) {
    const float h = eye_height * figure_height_scale;
    const float drop = figure.seated ? 0.0f : figure_crouch_drop * clamp01(figure.crouch);
    const glm::vec3 forward = yaw_direction(figure.yaw);
    const body_frame body{figure.position - world_up * (drop * h), forward, yaw_left(forward), h};
    const auto side = [](const bool right, const glm::vec3& left) { return right ? mirrored(left) : left; };
    const auto hanging = [&](const bool right) {
        return straight_arm(body.world(side(right, bent_at_hips(figure_shoulder, figure.stoop))),
            body.world(side(right, figure_hanging_hand_at(figure.stoop))),
            body.direction(glm::vec3(right ? 1.0f : -1.0f, 0.0f, 0.0f)), 1.0f);
    };
    std::array<figure_arm, 2> arms{hanging(false), hanging(true)};
    bool watch_may_rise = true;
    if (figure.seated) {
        arms = seated_arms(figure, body);
    } else if (figure.dap) {
        // The right hand out to the partner's, the left hanging.
        arms[1] = elsewhere_arm(figure.dap->shoulder, figure.dap->elbow, figure.dap->wrist, figure.dap->facing);
        watch_may_rise = !(figure.watch && figure.watch->right);
    } else if (figure.reach) {
        // The golfer's hand out to it, the other hanging.
        figure_arm& reaching = arms[figure.left_handed ? 0U : 1U];
        reaching = straight_arm(reaching.shoulder, *figure.reach, reaching.palm, 1.0f);
    } else if (figure.off_hand) {
        figure_arm& working = arms[figure.left_handed ? 1U : 0U];
        const glm::vec3 out = body.direction(side(figure.left_handed, glm::vec3(1.0f, 0.0f, -0.5f)));
        working = bent_arm(working.shoulder, figure_elbow(working.shoulder, *figure.off_hand, out, h), *figure.off_hand,
            working.palm, 1.0f);
    } else if (figure.push) {
        // Both hands from the bent shoulders, holding the roof's edge where
        // the cart is drawn, the elbows out and down; else open on it. Under
        // the edge the fingers go in under it, the palms up; through the
        // clean they let go and turn over to push up under it, the fingers
        // back and the palms to it (figure_shape.h figure_push_bend).
        const hand_frame under{safe_normalize(forward - 0.3f * world_up, forward), safe_normalize(world_up + 0.3f * forward, world_up)};
        const hand_frame pressing{safe_normalize(world_up - 0.4f * forward, world_up), safe_normalize(forward + 0.4f * world_up, forward)};
        const float clean = share(figure_righting_clean, figure_righting_press, figure.push_lift);
        const hand_frame held = hand_turned(under, pressing, clean);
        const float grip = clean < 0.5f ? glm::mix(push_under_grip, push_let_go_grip, 2.0f * clean)
                                        : glm::mix(push_let_go_grip, push_press_grip, 2.0f * clean - 1.0f);
        for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
            const glm::vec3 shoulder = body.world(bent_at_hips(side(i == 1U, figure_shoulder), figure.push_bend));
            if (figure.push_hands) {
                const glm::vec3 hand = (*figure.push_hands)[i];
                const glm::vec3 out = body.direction(side(i == 1U, glm::vec3(1.0f, -1.0f, 0.0f)));
                arms[i] = bent_arm(shoulder, figure_elbow(shoulder, hand, out, h), hand, held.facing, grip);
                arms[i].hand = held;
            } else {
                const glm::vec3 local = bent_at_hips(side(i == 1U, figure_shoulder), figure.push_bend);
                arms[i] = straight_arm(shoulder, body.world(local + figure_push_hand(figure.push_lift)), forward, 0.0f);
            }
        }
        watch_may_rise = false;
    } else if (figure.swing) {
        const auto posed = swing_arms_at(figure.position, figure.yaw, *figure.swing, eye_height, ball_radius);
        for (std::size_t i = 0; i < posed.size(); ++i) {
            arms[i] = elsewhere_arm(posed[i].shoulder, posed[i].elbow, posed[i].wrist, glm::vec3(0.0f));
        }
    }
    if (with_watch && watch_may_rise && figure.watch && figure.watch->raised > 0.0f) {
        const dap_hand_pose& hand = figure.watch->hand;
        arms[figure.watch->right ? 1U : 0U] = elsewhere_arm(hand.shoulder, hand.elbow, hand.wrist, hand.facing);
    }
    if (with_watch && compass_held_up(figure)) {
        const dap_hand_pose& hand = figure.compass->hand;
        arms[figure.compass->right ? 1U : 0U] = elsewhere_arm(hand.shoulder, hand.elbow, hand.wrist, hand.facing);
    }
    return arms;
}

std::array<std::optional<dap_hand_pose>, 2> figure_hands(const render_remote_avatar& figure, const float eye_height,
                                                         const float ball_radius, const dap_hand_size& size,
                                                         const bool with_watch) {
    std::array<std::optional<dap_hand_pose>, 2> hands;
    const std::array<figure_arm, 2> arms = figure_arms(figure, eye_height, ball_radius, with_watch);
    const float radius = figure_arm_radius * eye_height * figure_height_scale;
    for (std::size_t i = 0; i < arms.size(); ++i) {
        const figure_arm& arm = arms[i];
        if (arm.hand_elsewhere) { continue; }
        const bool right = i == 1U;
        const bool reaching = figure.reach && right != figure.left_handed;
        const bool holding = figure.held_bars[i] && !figure.seated && !figure.push && !reaching;
        const open_palm* carrying = figure.off_palm && !holding && !figure.seated && !figure.push && right == figure.left_handed
            ? &*figure.off_palm : nullptr;
        const hand_frame hand = holding ? hand_round(*figure.held_bars[i], arm.palm, right)
            : carrying != nullptr ? hand_turned(resting_hand(arm), {carrying->fingers, carrying->facing}, carrying->share)
                                  : resting_hand(arm);
        const float grip = carrying != nullptr ? glm::mix(arm.grip, carrying->grip, carrying->share) : holding && size.curl_radians > 0.0f
            ? fist_round_bar(figure.held_bars[i]->radius, size).bend / size.curl_radians
            : arm.round_bar > 0.0f && size.curl_radians > 0.0f
            ? glm::mix(arm.grip, arm.bend / size.curl_radians, arm.round_bar) : arm.grip;
        // The blocks are a right hand's (dap_pose.h): a left hand's thumb is on the other side.
        const glm::vec3 thumb = glm::cross(hand.fingers, hand.facing) * (i == 1U ? 1.0f : -1.0f);
        hands[i] = dap_hand_pose{arm.shoulder, arm.elbow, arm.wrist, arm.wrist + hand.fingers * (0.5f * size.palm.y), hand.fingers,
            hand.facing, thumb, grip, figure.yaw, radius, size};
    }
    return hands;
}
