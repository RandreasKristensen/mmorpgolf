#include "doctest.h"
#include "test_support.h"
#include "core/render_frame.h"
#include "renderer/camera_local.h"
#include "renderer/figure_shape.h"
#include "renderer/held_props.h"
#include "renderer/hud_overlay.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/prop_pieces.h"
#include "renderer/swing_pose.h"
#include "game/address_play.h"
#include "game/area_solids.h"
#include "game/carried_clubs.h"
#include "game/shot_simulation.h"
#include "game/swing.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

TEST_CASE("swing arms follow shot strength and use the same projected limbs in first person and on a figure") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.hand = hand;
        enter_addressing(state);
        state.address.look = down_look(state.tuning.camera);
        const address_stance stance = stance_at_address(state.area, state.address.setup, my_address_club(state), my_golfer_scale(state), state.tuning);
        const auto eye = my_address_eye(state);
        const glm::mat4 view = glm::lookAt(eye.position, eye.position + eye.direction, world_up);
        glm::vec3 rest(0.0f);
        float short_travel = 0.0f;
        for (const float raise : {0.0f, 0.2f, 0.8f, -0.8f}) {
            const auto club = club_pose_at(state, state.address.setup, raise, 1.0f, state.clubs[state.selected_club].model, test_props());
            REQUIRE(club);
            const auto arms = swing_arms_at(stance.position, stance.facing, *club,
                state.tuning.camera.walking_eye_height, state.tuning.scale.ball_visual_radius_meters);
            const glm::vec3 grip = swing_club_grip(*club, state.tuning.scale.ball_visual_radius_meters);
            const glm::vec3 shaft = swing_club_shaft(*club, state.tuning.scale.ball_visual_radius_meters);
            for (const swing_arm_pose& arm : arms) {
                CHECK(glm::length(arm.wrist - grip) < 0.15f);
                CHECK(glm::dot(arm.wrist - grip, shaft) < 0.0f);
                CHECK(glm::length(arm.elbow - (arm.shoulder + arm.wrist) * 0.5f) > 0.03f);
            }
            if (raise == 0.0f) { rest = arms.front().wrist; }
            if (raise == 0.2f) { short_travel = glm::length(arms.front().wrist - rest); }
            if (raise == 0.8f) { CHECK(glm::length(arms.front().wrist - rest) > short_travel + 0.1f); }

            prop_batch first_person;
            append_swing_hands(first_person, arms, test_scene_colors().figures.skin,
                remote_tint(test_scene_colors().figures, 0), true);
            render_remote_avatar avatar;
            avatar.position = stance.position;
            avatar.yaw = stance.facing;
            avatar.swing = *club;
            world_marker_batch figure;
            append_remote_avatar(figure, avatar, state.tuning.camera.walking_eye_height,
                state.tuning.scale.ball_visual_radius_meters, test_scene_colors());
            for (const mesh_instance& limb : first_person.instances(false, prop_mesh::cylinder)) {
                const auto match = std::find_if(figure.instances(prop_mesh::cylinder).begin(),
                    figure.instances(prop_mesh::cylinder).end(), [&](const mesh_instance& other) {
                        return near(limb.origin, other.origin, 0.0001f) && near(limb.axis_y, other.axis_y, 0.0001f);
                    });
                REQUIRE(match != figure.instances(prop_mesh::cylinder).end());
                for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
                    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f) * view;
                    const auto mine = project_to_screen(vp, limb.origin + limb.axis_y);
                    const auto theirs = project_to_screen(vp, match->origin + match->axis_y);
                    CHECK(mine.has_value() == theirs.has_value());
                    if (mine && theirs) {
                        CHECK(near(mine->x, theirs->x, 0.0001f));
                        CHECK(near(mine->y, theirs->y, 0.0001f));
                        // At address my forearms reach into the picture to the grip.
                        const bool forearm = std::any_of(arms.begin(), arms.end(), [&](const swing_arm_pose& arm) {
                            return near(limb.origin + limb.axis_y, arm.wrist, 0.0001f);
                        });
                        if (raise == 0.0f && forearm) { CHECK(std::abs(mine->x) < 1.0f); }
                    }
                }
            }
        }
    }
}

TEST_CASE("beer and smoking use one grip and can timeline in the holder frame at every view scale") {
    render_remote_avatar avatar;
    avatar.position = glm::vec3(3.0f, 0.0f, 2.0f);
    avatar.yaw = 0.7f;
    avatar.smoking = render_item_use{"cigarette", 0.5f};
    avatar.drinking = render_item_use{"beer_can", 0.0f};
    const auto other = remote_prop_holder(avatar, 1.65f, test_props());
    REQUIRE(other);
    const prop_holder mine = camera_prop_holder(glm::vec3(0, 1.65f, 0), glm::vec3(0, 1.65f, -1),
        held_use{&test_props().at("cigarette"), 0.5f}, held_use{&test_props().at("beer_can"), 0.0f});
    for (const float elapsed : {0.0f, 0.15f, 0.35f, 1.0f}) {
        const glm::mat4 own = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / mine.scale)) *
            glm::inverse(mine.frame) * held_can_frame(mine, elapsed);
        const glm::mat4 remote = glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / other->scale)) *
            glm::inverse(other->frame) * held_can_frame(*other, elapsed);
        for (int i = 0; i < 4; ++i) { CHECK(glm::length(own[i] - remote[i]) < 0.0001f); }
    }
    CHECK(mine.grip.smokable_filter == other->grip.smokable_filter);
    CHECK(mine.grip.smokable_tip == other->grip.smokable_tip);
    const glm::mat4 can = held_can_frame(*other, 1.0f);
    const glm::vec3 lip(can * glm::vec4(test_props().at("beer_can").point("pour"), 1.0f));
    const glm::vec3 opening_side = horizontal(lip - glm::vec3(can[3]));
    const glm::vec3 stream = horizontal(-glm::vec3(can[2]));
    CHECK(glm::dot(opening_side, stream) > 0.0f);
    const glm::vec3 head = avatar.position + world_up * (1.65f * figure_height_scale * figure_head_height);
    const glm::vec3 front = yaw_direction(avatar.yaw);
    const glm::mat4 vp = glm::perspective(glm::radians(50.0f), 4.0f / 3.0f, 0.05f, 100.0f) *
        glm::lookAt(head + front * 3.0f, head, world_up);
    const auto seen = project_to_screen(vp, lip);
    REQUIRE(seen);
    CHECK(std::abs(seen->x) < 0.9f);
    CHECK(std::abs(seen->y) < 0.9f);
    CHECK(glm::dot(glm::vec3(can[1]), head - lip) > 0.0f);
}

namespace {
// The nearest the segments a-b and c-d come to each other.
float segment_gap(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d) {
    float best = 1.0e9f;
    for (int i = 0; i <= 200; ++i) {
        const glm::vec3 p = a + (b - a) * (static_cast<float>(i) / 200.0f);
        const glm::vec3 cd = d - c;
        const float t = std::clamp(glm::dot(p - c, cd) / std::max(glm::dot(cd, cd), 1.0e-9f), 0.0f, 1.0f);
        best = std::min(best, glm::length(p - (c + cd * t)));
    }
    return best;
}
}

TEST_CASE("at address looking down my arms frame the setup: the ball and the clubhead stay in sight, the shaft rising into view") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.hand = hand;
        for (const club_definition& each : std::vector<club_definition>(state.clubs)) {
            apply_carried_clubs(state, club_inventory{{each.id}, 0});
            state.mode = game_mode::walking;
            enter_addressing(state);
            state.address.look = down_look(state.tuning.camera);
            const address_stance stance = stance_at_address(state.area, state.address.setup, my_address_club(state), my_golfer_scale(state), state.tuning);
            const auto eye = my_address_eye(state);
            const auto club = club_pose_at(state, state.address.setup, 0.0f, 1.0f, each.model, test_props());
            REQUIRE(club);
            const float ball_radius = state.tuning.scale.ball_visual_radius_meters;
            const auto arms = swing_arms_at(stance.position, stance.facing, *club, state.tuning.camera.walking_eye_height, ball_radius);
            const glm::vec3 ball = club->ball_position;
            const glm::vec3 grip = swing_club_grip(*club, ball_radius);
            const glm::vec3 shaft = swing_club_shaft(*club, ball_radius);
            const glm::vec3 head = grip + shaft * glm::dot(ball - grip, shaft);
            // The hand across its palm (swing_pose.cpp draws it 0.026 of the height thick).
            const float hand_radius = 0.026f * state.tuning.camera.walking_eye_height * figure_height_scale;
            for (const glm::vec3& seen : {ball, head}) {
                for (const swing_arm_pose& arm : arms) {
                    CHECK(segment_gap(eye.position, seen, arm.shoulder, arm.elbow) > arm.radius);
                    CHECK(segment_gap(eye.position, seen, arm.elbow, arm.wrist) > arm.radius);
                    CHECK(segment_gap(eye.position, seen, arm.wrist, arm.wrist) > hand_radius);
                }
            }
            const glm::mat4 view = glm::lookAt(eye.position, eye.position + eye.direction, world_up);
            for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
                const glm::mat4 vp = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f) * view;
                const auto ball_shown = project_to_screen(vp, ball);
                REQUIRE(ball_shown);
                CHECK(std::abs(ball_shown->x) < 0.5f);
                CHECK(std::abs(ball_shown->y) < 0.5f);
                // The shaft rises into the picture from the head, towards the hands below it.
                const auto mid_shaft = project_to_screen(vp, head + (grip - head) * 0.4f);
                REQUIRE(mid_shaft);
                CHECK(std::abs(mid_shaft->x) < 1.0f);
                CHECK(std::abs(mid_shaft->y) < 1.0f);
            }
        }
    }
}

TEST_CASE("at address I see through my figure's eyes: over the ball with a short club, inside it with a long one") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.hand = hand;
        float driver_inside = 0.0f;
        for (const club_definition& each : std::vector<club_definition>(state.clubs)) {
            apply_carried_clubs(state, club_inventory{{each.id}, 0});
            state.mode = game_mode::walking;
            enter_addressing(state);
            const address_stance stance = stance_at_address(state.area, state.address.setup, each.spec, 1.0f, state.tuning);
            const float h = state.tuning.camera.walking_eye_height * figure_height_scale;
            const glm::vec3 eye = bent_at_hips(figure_eye, figure_address_bend_radians);
            const glm::vec3 figure_eyes = stance.position + world_up * (eye.y * h) + yaw_direction(stance.facing) * (eye.z * h);
            CHECK(glm::length(figure_eyes - my_address_eye(state).position) < 0.03f);
            // How far inside the ball's line my eyes are, across it.
            const glm::vec3 across = yaw_direction(stance.facing);
            const float inside = glm::dot(state.address.setup.ball_start - my_address_eye(state).position, across);
            CHECK(inside > -0.05f);
            if (each.club_class == "putter") { CHECK(inside < 0.08f); }
            if (each.id == "driver") { driver_inside = inside; }
            if (each.club_class == "wedges") { CHECK(inside < 0.15f); }
        }
        CHECK(driver_inside > 0.2f);
    }
}

TEST_CASE("a club stands its golfer farther from the ball the longer and flatter it is, hands over the toes") {
    const auto& clubs = shipped_content().clubs;
    const lie_tuning& lies = shipped_content().tuning.lies;
    const auto distance = [&](const char* id) { return stance_ball_distance_meters(find_club(clubs, id)->spec, lies); };
    CHECK(distance("driver") > distance("seven_iron") + 0.1f);
    CHECK(distance("seven_iron") > distance("sand_wedge"));
    CHECK(distance("sand_wedge") > distance("putter"));
    CHECK(near(distance("driver"), 0.7f, 0.05f));
}

TEST_CASE("from my own eyes my figure is forearms, and over the ball my shoes: nothing above the elbows, nothing ahead walking") {
    game_state state = started_hole();
    const float h = state.tuning.camera.walking_eye_height * figure_height_scale;
    const auto highest = [](const world_marker_batch& batch) {
        float top = -1.0e9f;
        // A cylinder from its origin along axis_y; a sphere about its origin.
        for (const mesh_instance& part : batch.instances(prop_mesh::cylinder)) {
            top = std::max({top, part.origin.y, (part.origin + part.axis_y).y});
        }
        for (const mesh_instance& part : batch.instances(prop_mesh::sphere)) {
            top = std::max(top, part.origin.y + glm::length(part.axis_y));
        }
        return top;
    };
    // Walking, looking straight ahead: none of me in the middle of the picture.
    render_remote_avatar walking;
    walking.position = state.player.position;
    walking.yaw = state.player.yaw;
    world_marker_batch mine;
    append_remote_avatar(mine, walking, state.tuning.camera.walking_eye_height,
        state.tuning.scale.ball_visual_radius_meters, test_scene_colors(), figure_view::own_eyes);
    REQUIRE(!mine.instances(prop_mesh::cylinder).empty());
    CHECK(mine.instances(prop_mesh::sphere).empty());
    CHECK(highest(mine) < walking.position.y + figure_shoulder.y * h * 0.8f);
    const glm::vec3 eye = walking.position + world_up * state.tuning.camera.walking_eye_height;
    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), 16.0f / 9.0f, 0.05f, 100.0f) *
        glm::lookAt(eye, eye + yaw_direction(walking.yaw), world_up);
    for (const mesh_instance& part : mine.instances(prop_mesh::cylinder)) {
        if (const auto seen = project_to_screen(vp, part.origin)) {
            CHECK((std::abs(seen->x) > 0.5f || std::abs(seen->y) > 0.5f));
        }
    }
    // Over the ball: forearms to the grip and my two shoes, nothing above the elbows.
    enter_addressing(state);
    const address_stance stance = stance_at_address(state.area, state.address.setup, my_address_club(state), my_golfer_scale(state), state.tuning);
    const auto club = club_pose_at(state, state.address.setup, 0.0f, 1.0f, state.clubs[state.selected_club].model, test_props());
    REQUIRE(club);
    render_remote_avatar addressing;
    addressing.position = stance.position;
    addressing.yaw = stance.facing;
    addressing.swing = *club;
    const address_feet feet = my_address_feet(state);
    addressing.stance_feet = std::array<glm::vec3, 2>{feet.lead_foot, feet.trail_foot};
    world_marker_batch over_ball;
    append_remote_avatar(over_ball, addressing, state.tuning.camera.walking_eye_height,
        state.tuning.scale.ball_visual_radius_meters, test_scene_colors(), figure_view::own_eyes);
    const auto arms = swing_arms_at(stance.position, stance.facing, *club, state.tuning.camera.walking_eye_height,
        state.tuning.scale.ball_visual_radius_meters);
    CHECK(highest(over_ball) < std::max(arms[0].elbow.y, arms[1].elbow.y) + arms[0].radius + 0.001f);
    std::size_t shoes = 0;
    for (const mesh_instance& part : over_ball.instances(prop_mesh::sphere)) {
        shoes += std::min(horizontal_distance(part.origin, feet.lead_foot), horizontal_distance(part.origin, feet.trail_foot)) < 0.1f;
    }
    CHECK(shoes == 2U);
    // Others see all of me.
    world_marker_batch whole;
    append_remote_avatar(whole, addressing, state.tuning.camera.walking_eye_height,
        state.tuning.scale.ball_visual_radius_meters, test_scene_colors());
    CHECK(highest(whole) > stance.position.y + 0.7f * h);
}

TEST_CASE("a full swing goes through to a finish with the club over the head; a chip's is short and a putt's mirrors it") {
    const game_state tuned = started_hole();
    const club_definition& full_club = *std::find_if(tuned.clubs.begin(), tuned.clubs.end(),
        [](const club_definition& club) { return club.club_class != "putter"; });
    const club_definition& putter = *std::find_if(tuned.clubs.begin(), tuned.clubs.end(),
        [](const club_definition& club) { return club.club_class == "putter"; });
    const swing_tempo full = swing_tempo_for(full_club, tuned.tuning.swing);
    const swing_tempo putt = swing_tempo_for(putter, tuned.tuning.swing);
    const auto finished = [](const swing_tempo& tempo, const float backswing) {
        return swing_club_raise(swing_impact_seconds(tempo) + tempo.follow_seconds + tempo.follow_seconds * 0.5f, backswing, tempo);
    };
    CHECK(near(finished(full, 1.0f), -1.0f, 0.0001f));
    CHECK(near(finished(full, 0.75f), -1.0f, 0.0001f));
    CHECK(finished(full, 0.2f) < 0.0f);
    CHECK(finished(full, 0.2f) > -0.5f);
    CHECK(near(finished(putt, 0.4f), -0.4f, 0.0001f));
    float deepest = 0.0f;
    for (float backswing = 0.0f; backswing <= 1.1f; backswing += 0.05f) {
        CHECK(finished(full, backswing) <= deepest + 0.0001f);
        deepest = finished(full, backswing);
    }

    for (const handedness hand : {handedness::right, handedness::left}) {
        for (std::size_t c = 0; c < tuned.clubs.size(); ++c) {
            if (tuned.clubs[c].club_class == "putter") { continue; }
            game_state state = started_hole();
            state.hand = hand;
            state.selected_club = c;
            enter_addressing(state);
            const float radius = state.tuning.scale.ball_visual_radius_meters;
            const address_stance stance = stance_at_address(state.area, state.address.setup, my_address_club(state), my_golfer_scale(state), state.tuning);
            const eye_view eye = my_address_eye(state);
            const glm::vec3 target = yaw_direction(state.address.setup.aim_angle);
            const prop_model& model = test_props().at(state.clubs[c].model);
            const auto head_of = [&](const render_club_pose& pose) {
                return glm::vec3(swing_club_frame(pose, radius, model) * glm::vec4(model.point("face"), 1.0f));
            };
            const auto club = club_pose_at(state, state.address.setup, -1.0f, 1.0f, state.clubs[c].model, test_props());
            REQUIRE(club);
            const glm::vec3 grip = swing_club_grip(*club, radius);
            const glm::vec3 head = head_of(*club);
            const auto arms = swing_arms_at(stance.position, stance.facing, *club, state.tuning.camera.walking_eye_height, radius);
            // The hands high on the target side, above the shoulders; the
            // head over the eyes, down behind them away from the target.
            CHECK(grip.y > std::max(arms[0].shoulder.y, arms[1].shoulder.y));
            CHECK(glm::dot(grip - stance.position, target) > 0.0f);
            CHECK(head.y > eye.position.y);
            CHECK(glm::dot(head - grip, target) < -0.3f);

            // Face on, from beyond the ball: on the screen, the head is above
            // my eyes and on the side away from the target.
            const glm::vec3 golfer_to_ball = horizontal(state.ball->position - stance.position);
            const glm::vec3 camera = stance.position + safe_normalize(golfer_to_ball, target) * 6.0f + world_up * 1.2f;
            const glm::mat4 vp = glm::perspective(glm::radians(60.0f), 16.0f / 9.0f, 0.05f, 100.0f) *
                glm::lookAt(camera, stance.position + world_up * 1.2f, world_up);
            const auto seen_head = project_to_screen(vp, head);
            const auto seen_eye = project_to_screen(vp, eye.position);
            const auto seen_target = project_to_screen(vp, stance.position + target);
            const auto seen_feet = project_to_screen(vp, stance.position);
            REQUIRE(seen_head); REQUIRE(seen_eye); REQUIRE(seen_target); REQUIRE(seen_feet);
            CHECK(seen_head->y > seen_eye->y);
            CHECK((seen_head->x - seen_eye->x) * (seen_target->x - seen_feet->x) < 0.0f);

            // Seen from my own eyes the club never comes through them, back or through.
            for (float raise = -1.0f; raise <= 1.1f; raise += 0.05f) {
                const auto swung = club_pose_at(state, state.address.setup, raise, 1.0f, state.clubs[c].model, test_props());
                REQUIRE(swung);
                const glm::vec3 from = swing_club_grip(*swung, radius);
                const glm::vec3 to = head_of(*swung);
                const float along = std::clamp(glm::dot(eye.position - from, to - from) / glm::dot(to - from, to - from), 0.0f, 1.0f);
                CHECK(glm::length(eye.position - (from + (to - from) * along)) > 0.12f);
            }
        }
    }
}

TEST_CASE("every club addresses the ball at the middle of its drawn face, for both hands and golfer heights") {
    auto state = started_hole();
    for (const handedness hand : {handedness::right, handedness::left}) {
        state.hand = hand;
        for (const club_definition& club : std::vector<club_definition>(state.clubs)) {
            apply_carried_clubs(state, club_inventory{{club.id}, 0});
            state.mode = game_mode::walking;
            enter_addressing(state);
            state.address.look = down_look(state.tuning.camera);
            const auto& model = test_props().at(club.model);
            const club_fit fit = club_fit_of(model, club.spec.static_loft_degrees);
            for (const float height : {0.8f, 1.0f, 1.2f}) {
                for (const float turn : {-30.0f, 0.0f, 30.0f}) {
                    for (const float lean : {-6.0f, 0.0f, 12.0f}) {
                        for (const float tee_height : {0.0f, 0.05f}) {
                            render_club_pose pose;
                            pose.ball_position = drawn_ball_center(state.address.setup.ball_start, state.tuning.scale);
                            pose.ball_position.y += tee_height;
                            pose.surface_height = pose.ball_position.y - tee_height - state.tuning.scale.ball_visual_radius_meters;
                            pose.aim_angle = state.address.setup.aim_angle;
                            pose.left_handed = hand == handedness::left;
                            pose.loft_degrees = club.spec.static_loft_degrees;
                            pose.lie_degrees = posture_at_address(club.spec, height, state.tuning).shaft_degrees;
                            pose.face_turn = glm::radians(turn);
                            pose.shaft_lean = glm::radians(lean);
                            pose.fit = fit;
                            const float radius = state.tuning.scale.ball_visual_radius_meters;
                            const auto frame = swing_club_frame(pose, radius, model);
                            const auto pieces = prop_pieces(model, frame, club_head_pose(model, pose.loft_degrees));
                            const auto face = std::find_if(pieces.begin(), pieces.end(), [&](const prop_piece& piece) {
                                return piece.part->shape == prop_shape::panel && piece.part->color == model.color("face");
                            });
                            REQUIRE(face != pieces.end());
                            const glm::vec3 centre(face->model[3]);
                            const glm::vec3 across = glm::normalize(glm::vec3(face->model[0]));
                            const glm::vec3 up = glm::normalize(glm::vec3(face->model[1]));
                            const glm::vec3 normal = glm::normalize(glm::vec3(face->model[2]));
                            CHECK(near(glm::dot(pose.ball_position - centre, across), 0.0f, 0.0001f));
                            CHECK(near(glm::dot(pose.ball_position - centre, normal), radius, 0.0001f));
                            float lowest = pose.ball_position.y;
                            for (const auto& corner : pose.fit.head_corners) {
                                lowest = std::min(lowest, glm::vec3(frame * glm::vec4(corner + model.point("grip"), 1.0f)).y);
                            }
                            CHECK(near(lowest, *pose.surface_height, 0.0001f));
                            // Seen from my address eye, the face's centre line,
                            // offset by the ball radius, passes through the ball.
                            const auto eye = address_eye(state.area, state.address.setup, club.spec, height,
                                state.address.look, state.tuning);
                            for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
                                const auto vp = glm::perspective(glm::radians(60.0f), aspect, 0.01f, 100.0f) *
                                    glm::lookAt(eye.position, eye.position + eye.direction, world_up);
                                const auto ball = project_to_screen(vp, pose.ball_position);
                                const auto lower = project_to_screen(vp, centre + normal * radius - up * 0.1f);
                                const auto upper = project_to_screen(vp, centre + normal * radius + up * 0.1f);
                                REQUIRE(ball);
                                REQUIRE(lower);
                                REQUIRE(upper);
                                const glm::vec2 line = *upper - *lower;
                                const glm::vec2 offset = *ball - *lower;
                                CHECK(std::abs(line.x * offset.y - line.y * offset.x) / glm::length(line) < 0.0001f);
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("club heads and hands share raised mat clearance through the whole swing") {
    auto state = started_hole();
    auto& mat = state.area.tee_boxes.front();
    size_tee_mat(mat, state.tuning.tee_box);
    state.area.solids = standing_solids(state.area, state.tuning);
    state.area.solids_grid = build_solid_grid(state.area.solids, solid_grid_cell_size);
    enter_addressing(state);
    state.address.setup.ball_start = resting_ball_position(state.area, mat.center, state.tuning.scale.ball_physics_radius_meters);
    const float top = mat.center.y + mat.backing + mat.pile;
    for (const handedness hand : {handedness::right, handedness::left}) {
        state.address.setup.hand = hand;
        for (const float height : {0.8f, 1.0f, 1.2f}) {
            for (const auto& club : state.clubs) {
                state.address.setup.club_id = club.id;
                const auto& model = test_props().at(club.model);
                for (const float raise : {-0.3f, -0.02f, 0.0f, 0.02f, 0.3f, 1.0f}) {
                    const auto pose = club_pose_at(state, state.address.setup, raise, height, club.model, test_props());
                    REQUIRE(pose);
                    const auto frame = swing_club_frame(*pose, state.tuning.scale.ball_visual_radius_meters, model);
                    for (const auto& corner : pose->fit.head_corners) {
                        const glm::vec3 at = glm::vec3(frame * glm::vec4(corner + model.point("grip"),1));
                        if (on_tee_box(mat, at)) { CHECK(at.y >= top - 1e-4f); }
                    }
                    prop_batch drawn_club;
                    append_club_model(drawn_club, model, frame, pose->loft_degrees, test_scene_colors().glow);
                    float minimum = top;
                    for (const auto& vertex : drawn_club.opaque_vertices()) {
                        if (on_tee_box(mat, vertex.position)) { minimum = std::min(minimum, vertex.position.y); }
                    }
                    if (minimum < top - 1e-4f) {
                        std::cerr << club.id << " hand " << static_cast<int>(hand) << " height " << height << " raise " << raise
                                  << " minimum " << minimum << " top " << top << "\n";
                    }
                    CHECK(minimum >= top - 1e-4f);
                    const auto grip = glm::vec3(frame * glm::vec4(model.point("grip"),1));
                    CHECK(near(grip, swing_club_grip(*pose, state.tuning.scale.ball_visual_radius_meters), 1e-4f));
                    const auto eye = mat.center + glm::vec3(0,0.5f,-2);
                    const auto vp = glm::perspective(glm::radians(60.0f), 1.0f, 0.01f, 100.0f) * glm::lookAt(eye, mat.center, world_up);
                    const auto drawn = vp * glm::vec4(grip,1);
                    const auto held = vp * glm::vec4(swing_club_grip(*pose, state.tuning.scale.ball_visual_radius_meters),1);
                    CHECK(near(drawn.y/drawn.w, held.y/held.w, 1e-4f));
                }
            }
        }
    }
}
