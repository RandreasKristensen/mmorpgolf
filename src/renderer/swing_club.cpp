#include "renderer/swing_club.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/prop_pieces.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {
// The arms swing about the chest, this far up the shaft's line from the
// hands; at a full swing they turn arm_degrees and the wrists hinge the
// club hinge_degrees more. Through the ball they carry on past level to
// finish_arm_degrees, the hands high on the target side, and the wrists
// hinge again finish_hinge_degrees, the club past upright and down behind
// the head: a real swing's finish. A putt rocks the shoulders only: at its
// longest backswing the head goes back about half a metre.
constexpr float chest_from_grip = 0.55f;
constexpr float arm_degrees = 100.0f;
constexpr float hinge_degrees = 90.0f;
constexpr float finish_arm_degrees = 150.0f;
constexpr float finish_hinge_degrees = 100.0f;
constexpr float putt_arm_degrees = 18.0f;

struct club_address {
    glm::mat4 frame{1.0f};          // the club's turn at address, about its grip
    glm::vec3 grip{0.0f};
    glm::vec3 swing_axis{0.0f};     // turning about it takes the head back from the target, then up
    glm::vec3 chest{0.0f};
};

club_address address_of(const render_club_pose& pose, const float ball_visual_radius_meters) {
    const glm::vec3 forward = yaw_direction(pose.aim_angle);
    const glm::vec3 golfer = yaw_left(forward) * (pose.left_handed ? -1.0f : 1.0f);
    // Leant towards the golfer at the club's lie, as it is soled.
    const float lean = glm::radians(90.0f - pose.lie_degrees);
    const glm::vec3 shaft = glm::normalize(world_up * std::cos(lean) + golfer * std::sin(lean) +
                                           forward * std::tan(pose.shaft_lean));
    // Square to the path, then turned about the shaft as the face is opened.
    const glm::mat4 square = posed_model(glm::vec3(0.0f), shaft, forward, glm::vec3(pose.left_handed ? -1.0f : 1.0f, 1.0f, 1.0f));
    const glm::mat4 turned = glm::rotate(glm::mat4(1.0f), pose.face_turn, shaft) * square;
    const club_fit& fit = pose.fit;
    const glm::vec3 face_normal = glm::normalize(glm::vec3(turned * glm::vec4(fit.face_normal, 0.0f)));
    const float radius = std::max(0.02f, ball_visual_radius_meters);
    const glm::vec3 face_at = pose.ball_position - horizontal(face_normal) * radius;

    club_address out;
    const glm::vec3 face_from_grip = glm::vec3(turned * glm::vec4(fit.face_from_grip, 0.0f));
    out.grip = face_at - face_from_grip;
    // The head's lowest corner on the ground under the ball.
    float lowest = 0.0f;
    for (std::size_t i = 0; i < fit.head_corners.size(); ++i) {
        const float y = glm::vec3(turned * glm::vec4(fit.head_corners[i], 0.0f)).y;
        lowest = i == 0 ? y : std::min(lowest, y);
    }
    out.grip.y = pose.surface_height.value_or(pose.ball_position.y - radius) - lowest;
    // Moved back along the ground until the face's plane just touches the
    // ball, however it is turned and leant: the head is never in the ball.
    const glm::vec3 face_middle = out.grip + face_from_grip;
    const glm::vec3 level = safe_normalize(horizontal(face_normal), forward);
    const float gap = glm::dot(pose.ball_position - face_middle, face_normal) - radius;
    out.grip += level * (gap / std::max(0.1f, glm::dot(level, face_normal)));
    // Keep that contact in the middle from heel to toe, even when the sole
    // tips or the face opens. Sliding sideways preserves the face's gap.
    const glm::vec3 across = glm::vec3(turned * glm::vec4(fit.face_across, 0.0f));
    const glm::vec3 sideways = yaw_left(level);
    out.grip += sideways * (glm::dot(pose.ball_position - out.grip - face_from_grip, across) /
                             glm::dot(sideways, across));
    out.frame = turned;
    out.swing_axis = glm::normalize(glm::cross(shaft, forward));
    out.chest = out.grip + shaft * chest_from_grip;
    return out;
}

glm::mat4 turned_about(const glm::vec3& point, const glm::vec3& axis, const float radians) {
    return glm::translate(glm::mat4(1.0f), point) * glm::rotate(glm::mat4(1.0f), radians, axis) *
        glm::translate(glm::mat4(1.0f), -point);
}

// The arms' turn about the chest, then the wrists' about the hands: back
// as far as `raise`, or through (negative) to its share of the finish.
glm::mat4 swung(const club_address& address, const float raise, const bool putt) {
    if (putt) {
        return turned_about(address.chest, address.swing_axis, glm::radians(putt_arm_degrees) * raise);
    }
    const bool through = raise < 0.0f;
    const glm::mat4 arms =
        turned_about(address.chest, address.swing_axis, glm::radians(through ? finish_arm_degrees : arm_degrees) * raise);
    const glm::vec3 hands = glm::vec3(arms * glm::vec4(address.grip, 1.0f));
    return turned_about(hands, address.swing_axis, glm::radians(through ? finish_hinge_degrees : hinge_degrees) * raise) * arms;
}
}

prop_part_pose club_head_pose(const prop_model& club, const float loft_degrees, const float head_scale) {
    const bool lofted = std::any_of(club.parts.begin(), club.parts.end(),
                                    [](const prop_part& part) { return part.tag == "club_head"; });
    // Lofted about the face's leading edge (its panel's width), heelwards:
    // any other axis turns a lofted face off the line, the more the loft.
    const glm::vec3 face = club.point("face");
    const glm::vec3 heel = club.point("heel");
    glm::vec3 along(heel.x - face.x, heel.y - face.y, 0.0f);
    for (const prop_piece& piece : prop_pieces(club, glm::mat4(1.0f))) {
        if (piece.part->tag == "club_head" && piece.part->shape == prop_shape::panel && piece.part->color == club.color("face")) {
            const glm::vec3 edge(glm::vec2(piece.model[0]), 0.0f);
            along = glm::dot(edge, along) < 0.0f ? -edge : edge;
        }
    }
    along = safe_normalize(along, glm::vec3(1.0f, 0.0f, 0.0f));
    const glm::mat4 grown = glm::translate(glm::mat4(1.0f), face) * glm::scale(glm::mat4(1.0f), glm::vec3(head_scale)) *
        glm::translate(glm::mat4(1.0f), -face);
    return prop_part_pose{"club_head", (lofted ? turned_about(face, along, -glm::radians(loft_degrees)) : glm::mat4(1.0f)) * grown};
}

float club_head_scale(const world_scale_tuning& scale) {
    return scale.ball_physics_radius_meters > 0.0f ? scale.ball_visual_radius_meters / scale.ball_physics_radius_meters : 1.0f;
}

club_fit club_fit_of(const prop_model& club, const float loft_degrees, const float head_scale) {
    const glm::vec3 grip = club.point("grip");
    club_fit fit;
    const canonical_meshes meshes;
    for (const prop_piece& piece : prop_pieces(club, glm::mat4(1.0f), club_head_pose(club, loft_degrees, head_scale))) {
        if (piece.part->tag != "club_head") { continue; }
        if (piece.part->shape == prop_shape::panel && piece.part->color == club.color("face")) {
            fit.face_from_grip = glm::vec3(piece.model[3]) - grip;
            fit.face_across = glm::normalize(glm::vec3(piece.model[0]));
            fit.face_normal = glm::normalize(glm::vec3(piece.model[2]));
        }
        const auto& vertices = meshes.vertices(piece.mesh);
        for (std::size_t i = 0; i < vertices.size(); i += canonical_meshes::floats_per_vertex) {
            const glm::vec3 point = glm::vec3(piece.model * glm::vec4(vertices[i], vertices[i + 1], vertices[i + 2], 1)) - grip;
            if (std::find(fit.head_corners.begin(), fit.head_corners.end(), point) == fit.head_corners.end()) {
                fit.head_corners.push_back(point);
            }
        }
    }
    return fit;
}

glm::mat4 club_stamp_frame(const prop_model& club, const float loft_degrees, const float head_scale) {
    const glm::vec3 right = glm::normalize(club.point("stamp_right"));
    const glm::vec3 normal = glm::normalize(club.point("stamp_normal"));
    glm::mat4 board(1.0f);
    board[0] = glm::vec4(right, 0.0f);
    board[1] = glm::vec4(glm::cross(normal, right), 0.0f);
    board[2] = glm::vec4(normal, 0.0f);
    board[3] = glm::vec4(club.point("stamp_center"), 1.0f);
    return club_head_pose(club, loft_degrees, head_scale).frame * board;
}

void append_club_model(prop_batch& batch, const prop_model& club, const glm::mat4& frame,
                       const float loft_degrees, const glow_floors& glow, const float head_scale) {
    append_prop_model(batch, club, frame, glow, std::nullopt, std::nullopt, club_head_pose(club, loft_degrees, head_scale));
    if (!club.stamp.empty()) { batch.append_stamp(prop_stamp{&club, frame * club_stamp_frame(club, loft_degrees, head_scale)}); }
}

glm::vec3 swing_club_grip(const render_club_pose& pose, const float ball_visual_radius_meters) {
    const club_address address = address_of(pose, ball_visual_radius_meters);
    return glm::vec3(swung(address, pose.raise, pose.putt) * glm::vec4(address.grip, 1.0f)) + world_up * pose.surface_lift;
}

glm::vec3 swing_club_shaft(const render_club_pose& pose, const float ball_visual_radius_meters) {
    const club_address address = address_of(pose, ball_visual_radius_meters);
    return glm::normalize(glm::vec3((swung(address, pose.raise, pose.putt) * address.frame)[1]));
}

glm::mat4 swing_club_frame(const render_club_pose& pose, const float ball_visual_radius_meters, const prop_model& club) {
    const club_address address = address_of(pose, ball_visual_radius_meters);
    return glm::translate(glm::mat4(1.0f), world_up * pose.surface_lift) *
        swung(address, pose.raise, pose.putt) * glm::translate(glm::mat4(1.0f), address.grip) * address.frame *
        glm::translate(glm::mat4(1.0f), -club.point("grip"));
}

void append_swing_club(prop_batch& batch, const render_club_pose& pose, const float ball_visual_radius_meters,
                       const prop_model& club, const glow_floors& glow) {
    append_club_model(batch, club, swing_club_frame(pose, ball_visual_radius_meters, club), pose.loft_degrees, glow, pose.head_scale);
}
