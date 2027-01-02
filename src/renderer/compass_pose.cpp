#include "renderer/compass_pose.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>

namespace {
// The furthest round from the chest's facing the compass is held up to read.
constexpr float compass_reach_degrees = 70.0f;
// Held, its elbow bends down and this much out from the body.
constexpr float held_elbow_out = 0.6f;
// The fingers point this much in across the body from straight ahead.
constexpr float held_fingers_in = 0.35f;
}

compass_pose compass_pose_at(const float yaw, const float eye_height, const eye_view& eye, const bool right,
                             const float raised, const float meters_per_unit, const compass_tuning& tuning,
                             const dap_hand_size& hand_size, const swing_arm_pose& resting_arm,
                             const std::optional<dap_hand_pose>& resting_hand) {
    const float h = eye_height * figure_height_scale;
    const float unit = 1.0f / meters_per_unit;
    const glm::vec3 forward = yaw_direction(yaw);
    // Along the figure's left: its own side, out from the body.
    const float side = right ? -1.0f : 1.0f;
    const glm::vec3 out = yaw_left(forward) * side;
    const float amount = clamp01(raised);
    const float eased = amount * amount * (3.0f - 2.0f * amount);
    const glm::mat4 view = camera_view_frame(eye.position, eye.position + eye.direction);
    // Held where the tuning puts it in the view, level so the needle swings
    // free, its top the way I look.
    const glm::vec3 held_at =
        glm::vec3(view * glm::vec4(glm::vec3(side * tuning.side_meters, -tuning.below_eye_meters, tuning.ahead_meters) * unit, 1.0f));
    const glm::vec3 top = safe_normalize(horizontal(eye.direction), forward);
    // Flat in the palm, the fingers ahead and a little in across the body.
    const hand_frame held{safe_normalize(top - out * held_fingers_in, top), world_up};
    const glm::vec3 palm = held_at - world_up * (0.5f * hand_size.palm.z);
    const glm::vec3 lifted_wrist = palm - held.fingers * (0.5f * hand_size.palm.y);
    const glm::vec3 wrist = glm::mix(resting_arm.wrist, lifted_wrist, eased);
    const glm::vec3 resting_bend = resting_arm.elbow - 0.5f * (resting_arm.shoulder + resting_arm.wrist);
    const glm::vec3 elbow =
        figure_elbow(resting_arm.shoulder, wrist, glm::mix(resting_bend, -world_up + out * held_elbow_out, eased), h);
    const hand_frame hand = resting_hand ? hand_turned({resting_hand->fingers, resting_hand->facing}, held, eased) : held;
    const glm::vec3 palm_at = wrist + hand.fingers * (0.5f * hand_size.palm.y);

    compass_pose pose;
    pose.right = right;
    pose.raised = amount;
    pose.frame = posed_model(palm_at + hand.facing * (0.5f * hand_size.palm.z), safe_normalize(glm::mix(forward, top, eased), top),
                             hand.facing, glm::vec3(unit));
    // The hand blocks are a right hand's (dap_pose.h): a left hand's thumb is on the other side.
    pose.hand = dap_hand_pose{resting_arm.shoulder, elbow, wrist, palm_at, hand.fingers, hand.facing,
        glm::cross(hand.fingers, hand.facing) * (right ? 1.0f : -1.0f),
        glm::mix(resting_hand ? resting_hand->grip : 0.0f, tuning.grip, eased), yaw, resting_arm.radius, hand_size};
    return pose;
}

compass_pose compass_pose_for(const render_remote_avatar& figure, const eye_view& eye, const float raised, const game_tuning& tuning) {
    eye_view held = eye;
    const float chest = figure.yaw + (figure.seated ? figure.look_back.twist : 0.0f);
    const float off = wrap_angle(std::atan2(eye.direction.x, eye.direction.z) - chest);
    const float reach = glm::radians(compass_reach_degrees);
    if (std::abs(off) > reach) {
        held.direction = glm::angleAxis(std::copysign(reach, off) - off, world_up) * eye.direction;
    }
    const float height = tuning.camera.walking_eye_height * figure.scale;
    const float h = height * figure_height_scale;
    // In the hand without the clubs, rising from the arm and hand as drawn; in
    // the other while that one holds something.
    const bool free_right = figure.left_handed;
    const bool right = figure.held_bars[free_right ? 1U : 0U] || figure.off_palm ? !free_right : free_right;
    const std::size_t index = right ? 1U : 0U;
    const figure_arm arm = figure_arms(figure, height, tuning.scale.ball_visual_radius_meters, false)[index];
    const dap_hand_size hand_size = golfer_hand_size(tuning);
    const auto resting_hand = figure_hands(figure, height, tuning.scale.ball_visual_radius_meters, hand_size, false)[index];
    swing_arm_pose rest;
    rest.shoulder = arm.shoulder;
    rest.elbow = arm.elbow;
    rest.wrist = arm.wrist;
    rest.radius = figure_arm_radius * h;
    return compass_pose_at(figure.yaw, height, held, right, raised, tuning.scale.meters_per_world_unit, tuning.player.compass,
                           hand_size, rest, resting_hand);
}

prop_part_pose compass_needle_pose(const glm::mat4& frame) {
    const glm::vec3 north(0.0f, 0.0f, -1.0f);
    const float across = glm::dot(north, safe_normalize(glm::vec3(frame[0]), glm::vec3(1.0f, 0.0f, 0.0f)));
    const float ahead = glm::dot(north, safe_normalize(glm::vec3(frame[1]), glm::vec3(0.0f, 0.0f, -1.0f)));
    // Turning the model's +y counter-clockwise about its z by this brings it
    // to (-sin, cos): north's way across the face.
    return prop_part_pose{"needle", glm::rotate(glm::mat4(1.0f), std::atan2(-across, ahead), glm::vec3(0.0f, 0.0f, 1.0f))};
}

void append_compass(prop_batch& batch, const compass_pose& pose, const prop_model& compass, const glow_floors& glow,
                    const glm::vec3& skin, const glm::vec3& shirt) {
    append_prop_model(batch, compass, pose.frame, glow, std::nullopt, std::nullopt, compass_needle_pose(pose.frame));
    append_dap_hand(batch, pose.hand, skin, shirt, false);
}
