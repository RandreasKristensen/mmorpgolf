// The shared club pose over the sampled playing surface, including raised
// mat clearance. My view, other golfers and shadows all use this pose.
#include "core/render_frame.h"
#include "game/address_view.h"
#include "game/play_area.h"
#include "game/shot_setup.h"
#include "physics/vector_math.h"
#include "renderer/swing_club.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <glm/trigonometric.hpp>

namespace {
// The ground a head is laid on is read this far either side of the ball, and
// the club tips with it by this much at most, on either axis.
constexpr float sole_span_meters = 0.15f;
constexpr float most_sole_tip = 0.35f;
// A head this far over the ball's ground is in the air: nothing under it to clear.
constexpr float swung_clear_meters = 0.6f;
constexpr int sole_passes = 2;

// What the head meets under `point`: the top of a mat, else the ground.
float under_head(const game_state& game, const glm::vec3& point) {
    const bool over_mat = std::any_of(game.area.tee_boxes.begin(), game.area.tee_boxes.end(),
                                      [&](const tee_box& tee) { return !tee.grass && on_tee_box(tee, point); });
    if (over_mat) {
        const terrain_sample surface = sample_area(game.area, point);
        if (surface.top_solid >= 0 && game.area.solids[static_cast<std::size_t>(surface.top_solid)].kind == solid_kind::mat) {
            return surface.point.y;
        }
    }
    return terrain_height(game.area, point);
}

// How far the head of `pose` must rise to lie on what is under it (negative:
// come down to it).
float head_rise(const game_state& game, const render_club_pose& pose, const prop_model& model) {
    const glm::mat4 frame = swing_club_frame(pose, game.tuning.scale.ball_visual_radius_meters, model);
    const glm::vec3 grip = model.point("grip");
    const float clear = pose.ball_position.y + swung_clear_meters / game.tuning.scale.meters_per_world_unit;
    float rise = -std::numeric_limits<float>::max();
    for (const glm::vec3& corner : pose.fit.head_corners) {
        const glm::vec3 point = glm::vec3(frame * glm::vec4(corner + grip, 1.0f));
        if (point.y < clear) {
            rise = std::max(rise, under_head(game, point) - point.y);
        }
    }
    return rise;
}
}

std::optional<render_club_pose> club_pose_at(const game_state& game, const shot_setup& setup, const float raise, const float scale,
                                             const std::string& club_model, const prop_catalog& props) {
    const auto model = props.find(club_model);
    if (model == props.end()) {
        return std::nullopt;
    }
    render_club_pose pose;
    pose.ball_position = drawn_ball_center(setup.ball_start, game.tuning.scale);
    pose.aim_angle = setup.aim_angle;
    pose.face_turn = world_face_yaw(setup) - setup.aim_angle;
    if (const club_definition* club = find_club(game.clubs, setup.club_id)) {
        pose.shaft_lean =
            glm::radians(game.tuning.swing.ball_position_loft_degrees) * (club->spec.stock_ball_position - setup.ball_position);
        pose.putt = club->club_class == "putter";
        pose.loft_degrees = club->spec.static_loft_degrees;
        // Held as this golfer's height has it: a tall one's more upright, toe down.
        const address_posture posture = posture_at_address(club->spec, scale, game.tuning);
        pose.lie_degrees = posture.shaft_degrees;
        pose.bend_radians = posture.bend_radians;
    }
    // Soled on the ground as it lies: with it rising away from the golfer the
    // shaft is held flatter, with it rising towards the target leant back.
    const float span = sole_span_meters / game.tuning.scale.meters_per_world_unit;
    const glm::vec3 forward = yaw_direction(setup.aim_angle);
    const glm::vec3 golfer = yaw_left(forward) * hand_sign(setup.hand);
    const auto rise_along = [&](const glm::vec3& way) {
        const float rise = terrain_height(game.area, setup.ball_start + way * span) - terrain_height(game.area, setup.ball_start - way * span);
        return std::clamp(std::atan2(rise, 2.0f * span), -most_sole_tip, most_sole_tip);
    };
    pose.lie_degrees -= glm::degrees(rise_along(-golfer));
    pose.shaft_lean -= rise_along(forward);
    pose.left_handed = setup.hand == handedness::left;
    pose.club_model = club_model;
    pose.head_scale = club_head_scale(game.tuning.scale);
    pose.fit = club_fit_of(model->second, pose.loft_degrees, pose.head_scale);
    pose.surface_height = sample_area(game.area, setup.ball_start).point.y;
    // At rest the head lies on what is under it; swung, the whole pose rises over what it would cut.
    for (int pass = 0; pass < sole_passes; ++pass) {
        *pose.surface_height += head_rise(game, pose, model->second);
    }
    pose.raise = raise;
    if (raise != 0.0f) {
        pose.surface_lift = std::max(0.0f, head_rise(game, pose, model->second));
    }
    return pose;
}

