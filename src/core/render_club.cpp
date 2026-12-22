// The shared club pose over the sampled playing surface, including raised
// mat clearance. My view, other golfers and shadows all use this pose.
#include "core/render_frame.h"
#include "game/address_view.h"
#include "game/play_area.h"
#include "game/shot_setup.h"
#include "renderer/swing_club.h"
#include <algorithm>
#include <cstddef>
#include <glm/trigonometric.hpp>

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
    pose.raise = raise;
    pose.left_handed = setup.hand == handedness::left;
    pose.club_model = club_model;
    pose.head_scale = club_head_scale(game.tuning.scale);
    pose.fit = club_fit_of(model->second, pose.loft_degrees, pose.head_scale);
    pose.surface_height = sample_area(game.area, setup.ball_start).point.y;
    const auto frame = swing_club_frame(pose, game.tuning.scale.ball_visual_radius_meters, model->second);
    const glm::vec3 grip = model->second.point("grip");
    for (const auto& corner : pose.fit.head_corners) {
        const glm::vec3 point = glm::vec3(frame * glm::vec4(corner + grip, 1));
        const bool over_mat = std::any_of(game.area.tee_boxes.begin(), game.area.tee_boxes.end(),
            [&](const tee_box& tee) { return !tee.grass && on_tee_box(tee, point); });
        if (!over_mat) { continue; }
        const auto surface = sample_area(game.area, point);
        if (surface.top_solid >= 0 && game.area.solids[static_cast<std::size_t>(surface.top_solid)].kind == solid_kind::mat) {
            pose.surface_lift = std::max(pose.surface_lift, surface.point.y - point.y);
        }
    }
    return pose;
}

