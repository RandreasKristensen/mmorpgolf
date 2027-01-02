#include "renderer/watch_pose.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <cmath>
#include <glm/common.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

namespace {
// The furthest round from the chest's facing the watch is held up to read.
constexpr float watch_reach_degrees = 70.0f;
// How far into the raise the resting hand has relaxed on its forearm.
constexpr float watch_relaxed_until = 0.8f;

// How far the forearm rolls about `along` (elbow to hand) to turn the palm from
// `from` to `to`: the way that lifts the thumb over the top, as an arm turns
// to show the back of its wrist. The two are near opposite, so the short way
// round would flip with the slightest look.
float forearm_roll(const glm::vec3& along, const glm::vec3& from, const glm::vec3& to, const bool right_arm) {
    const float way = right_arm ? -1.0f : 1.0f;
    const float turn = way * std::atan2(glm::dot(glm::cross(from, to), along), glm::dot(from, to));
    return way * (turn < -glm::half_pi<float>() ? turn + glm::two_pi<float>() : turn);
}
}

watch_pose watch_pose_at(const glm::vec3& feet, const float yaw, const float eye_height,
    const eye_view& eye, const bool left_handed, const float raised, const float meters_per_unit,
    const watch_tuning& tuning, const dap_hand_size& hand_size,
    const std::optional<swing_arm_pose>& resting_arm, const std::optional<dap_hand_pose>& resting_hand) {
    const float h = eye_height * figure_height_scale;
    const float unit = 1.0f / meters_per_unit;
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 left = yaw_left(forward);
    const float side = left_handed ? -1.0f : 1.0f;
    const glm::vec3 out = left * side;
    swing_arm_pose rest;
    rest.shoulder = feet + left * (side * figure_shoulder.x * h) + world_up * (figure_shoulder.y * h);
    rest.wrist = feet + left * (side * figure_hanging_hand.x * h) + world_up * (figure_hanging_hand.y * h);
    rest.elbow = 0.5f * (rest.shoulder + rest.wrist);
    rest.radius = figure_arm_radius * h;
    if (resting_arm) { rest = *resting_arm; }
    const float amount = std::clamp(raised, 0.0f, 1.0f);
    const float eased = amount * amount * (3.0f - 2.0f * amount);
    const glm::mat4 view = camera_view_frame(eye.position, eye.position + eye.direction);
    // Raised, the watch is read where the tuning puts it, its forearm across
    // the line of sight and level on the screen: the hand in, the elbow out.
    const glm::vec3 read_at =
        glm::vec3(view * glm::vec4(glm::vec3(side * tuning.side_meters, -tuning.below_eye_meters, tuning.ahead_meters) * unit, 1.0f));
    const glm::vec3 sight = safe_normalize(eye.position - read_at, -glm::vec3(view[2]));
    const glm::vec3 view_out = glm::vec3(view[0]) * side;
    const glm::vec3 inwards = -safe_normalize(view_out - sight * glm::dot(view_out, sight), out);
    const float from_wrist = tuning.from_wrist_meters * unit;
    const float forearm = 0.5f * glm::length(figure_hanging_hand - figure_shoulder) * h;
    const glm::vec3 lifted_wrist = read_at + inwards * from_wrist;
    const glm::vec3 wrist = glm::mix(rest.wrist, lifted_wrist, eased);
    // Read, the forearm lies across the line of sight; on the way up the arm
    // keeps its own lengths from the shoulder, bending the way the reading
    // pose does, never shrinking.
    const glm::vec3 lifted_elbow = lifted_wrist - inwards * forearm;
    const glm::vec3 rising_elbow =
        figure_elbow(rest.shoulder, wrist, glm::mix(rest.elbow, lifted_elbow, eased) - 0.5f * (rest.shoulder + wrist), h);
    const glm::vec3 elbow = glm::mix(rising_elbow, lifted_elbow, eased * eased);
    const glm::vec3 to_hand = safe_normalize(wrist - elbow, -world_up);
    // Worn as a real watch: on the back of the wrist, just up the forearm from
    // the hand. The back of the wrist faces out from the body hanging and the
    // eye raised; its top is away from the thumb, so it reads upright raised
    // and never turns on the wrist.
    glm::vec3 normal = safe_normalize(glm::mix(out, sight, eased) - to_hand * glm::dot(glm::mix(out, sight, eased), to_hand), out);
    hand_frame hand{to_hand, -normal};
    float grip = 1.0f;
    if (resting_hand) {
        // From the hand as it rests, first straightening onto its forearm (a
        // hand round the wheel lets go of it), then the forearm rolling it to
        // the raised fist, evenly all through the raise as it has far to go: the fingers stay in line with the forearm, so the
        // wrist never bends back. The watch is on the back of its wrist all
        // the way.
        const glm::vec3 raised_back = safe_normalize(sight - to_hand * glm::dot(sight, to_hand), normal);
        const hand_frame resting{resting_hand->fingers, resting_hand->facing};
        const hand_frame relaxed = relaxed_hand(resting, rest.wrist - rest.elbow, to_hand);
        hand = hand_turned(resting, relaxed, clamp01(eased / watch_relaxed_until));
        const glm::quat roll = glm::angleAxis(forearm_roll(to_hand, relaxed.facing, -raised_back, left_handed) *
            amount, to_hand);
        hand = {roll * hand.fingers, roll * hand.facing};
        normal = safe_normalize(to_hand * glm::dot(hand.facing, to_hand) - hand.facing, normal);
        grip = glm::mix(resting_hand->grip, 1.0f, eased);
    }
    const glm::vec3 twelve = safe_normalize(glm::cross(normal, to_hand) * side, glm::vec3(view[1]));
    watch_pose pose;
    pose.right = left_handed;
    pose.raised = amount;
    pose.wrist_radius = rest.radius;
    pose.frame = posed_model(wrist - to_hand * from_wrist + normal * rest.radius, twelve, normal, glm::vec3(unit));
    // A fist, its back and the watch to the eye. The hand blocks are a right
    // hand's (dap_pose.h): a left hand's thumb is on the other side.
    dap_hand_size fist = hand_size;
    fist.curl_radians = glm::radians(tuning.fist_curl_degrees);
    pose.hand = dap_hand_pose{rest.shoulder, elbow, wrist,
        wrist + hand.fingers * (0.5f * hand_size.palm.y), hand.fingers, hand.facing,
        glm::cross(hand.fingers, hand.facing) * (left_handed ? 1.0f : -1.0f), grip, yaw, rest.radius, fist};
    return pose;
}

float read_watch_size(const watch_pose& pose, const glm::vec3& eye, const float magnification) {
    // Grown only as far as the face is turned to the eye: turned away, the
    // line to the eye runs through the forearm under it.
    const glm::vec3 at(pose.frame[3]);
    const float facing = glm::dot(safe_normalize(glm::vec3(pose.frame[2]), world_up), safe_normalize(eye - at, world_up));
    return glm::mix(1.0f, magnification, pose.raised * std::max(facing, 0.0f));
}

glm::mat4 read_watch_frame(const watch_pose& pose, const glm::vec3& eye, const float magnification) {
    const float size = read_watch_size(pose, eye, magnification);
    glm::mat4 frame = pose.frame;
    frame[3] += glm::vec4((eye - glm::vec3(frame[3])) * (1.0f - 1.0f / size), 0.0f);
    return frame;
}

void append_watch_strap(prop_batch& batch, const prop_model& watch, const glm::mat4& frame, const float wrist_radius) {
    // In the watch's own metres (its frame scales them to the world): the
    // arm's middle under the case back, the strap's middle a half thickness
    // out from the skin, from the lug at twelve round under the wrist to six.
    const float scale = std::max(glm::length(glm::vec3(frame[0])), 1.0e-6f);
    const float radius = wrist_radius / scale;
    const float thickness = watch.number("strap_thickness");
    const float width = watch.number("strap_width");
    const glm::vec3 lug = watch.point("lug_end");
    const glm::vec3 axis(0.0f, 0.0f, -radius);
    const float start = std::atan2(lug.y, lug.z + radius);
    // Each link is straight between its ends: they stand out far enough
    // that its middle, too, rests on the skin rather than in it.
    const float step = (glm::two_pi<float>() - 2.0f * start) / static_cast<float>(watch_strap_links - 1);
    const float strap = (radius + 0.5f * thickness) / std::cos(0.5f * step);
    std::array<glm::vec3, watch_strap_links + 2> path;
    path.front() = lug;
    path.back() = glm::vec3(lug.x, -lug.y, lug.z);
    for (std::size_t i = 0; i < watch_strap_links; ++i) {
        const float angle = start + step * static_cast<float>(i);
        path[i + 1] = axis + glm::vec3(0.0f, std::sin(angle), std::cos(angle)) * strap;
    }
    const std::array<glm::vec3, 2> links{watch.color("steel"), watch.color("brushed")};
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
        const glm::vec3 middle = 0.5f * (path[i] + path[i + 1]);
        const glm::vec3 along = path[i + 1] - path[i];
        // Its face square to the strap's run, outwards (the lugs' links run straight in).
        glm::vec3 away = glm::cross(glm::vec3(1.0f, 0.0f, 0.0f), along);
        if (glm::dot(away, middle - axis) < 0.0f) { away = -away; }
        const glm::mat4 link = frame * posed_model(middle, along, away, glm::vec3(1.0f));
        for (const glm::mat4& face : box_face_models(link, glm::vec3(0.5f * width, 0.5f * glm::length(along), 0.5f * thickness))) {
            batch.append(prop_mesh::quad, face, links[i % links.size()], 0.0f);
        }
    }
}

std::size_t watch_strap_vertex_count() {
    return (watch_strap_links + 1) * 6 * prop_mesh_vertex_count(prop_mesh::quad);
}

void append_watch_hand(prop_batch& batch, const watch_pose& pose,
    const glm::vec3& skin, const glm::vec3& shirt, const bool arm) {
    append_dap_hand(batch, pose.hand, skin, shirt, arm);
}

watch_pose watch_pose_for(const render_remote_avatar& figure, const eye_view& eye,
    const float raised, const game_tuning& tuning) {
    // Held up where I look, but no further round from where my chest faces
    // than an arm reaches: looking back from a seat, it comes round with the
    // body as it turns.
    eye_view held = eye;
    const float chest = figure.yaw + (figure.seated ? figure.look_back.twist : 0.0f);
    const float off = wrap_angle(std::atan2(eye.direction.x, eye.direction.z) - chest);
    const float reach = glm::radians(watch_reach_degrees);
    if (std::abs(off) > reach) {
        held.direction = glm::angleAxis(std::copysign(reach, off) - off, world_up) * eye.direction;
    }
    const float height = tuning.camera.walking_eye_height * figure.scale;
    const float h = height * figure_height_scale;
    const glm::vec3 feet = figure.position - world_up * (figure.seated ? 0.0f : figure_crouch_drop * figure.crouch * h);
    // It rises from the arm and hand as drawn.
    const std::size_t side = figure.left_handed ? 1U : 0U;
    figure_arm arm = figure_arms(figure, height, tuning.scale.ball_visual_radius_meters, false)[side];
    dap_hand_size fist = golfer_hand_size(tuning);
    fist.curl_radians = glm::radians(tuning.player.watch.fist_curl_degrees);
    auto resting_hand = figure_hands(figure, height, tuning.scale.ball_visual_radius_meters, fist, false)[side];
    if (compass_held_up(figure) && figure.compass->right == figure.left_handed) {
        // The compass has this arm up: the watch is worn on it there.
        const dap_hand_pose& hand = figure.compass->hand;
        arm.shoulder = hand.shoulder;
        arm.elbow = hand.elbow;
        arm.wrist = hand.wrist;
        resting_hand = hand;
    }
    swing_arm_pose rest;
    rest.shoulder = arm.shoulder;
    rest.elbow = arm.elbow;
    rest.wrist = arm.wrist;
    rest.radius = figure_arm_radius * h;
    return watch_pose_at(feet, figure.yaw, height, held, figure.left_handed, raised,
        tuning.scale.meters_per_world_unit, tuning.player.watch, golfer_hand_size(tuning), rest, resting_hand);
}
