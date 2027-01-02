#include "doctest.h"
#include "test_support.h"

#include "game/watch_state.h"
#include "game/watch_action.h"
#include "game/motion_sync.h"
#include "core/render_frame.h"
#include "core/vcr_frame.h"
#include "renderer/prop_frame.h"
#include "renderer/hole_sign_batch.h"
#include "renderer/hole_sign_face.h"
#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/hud_overlay.h"
#include "renderer/watch_pose.h"

#include <cmath>
#include <algorithm>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
const watch_tuning timing{.35f, .25f, .36f, .18f, .10f, .035f, .08f};
}

TEST_CASE("watch timeline reverses from its current raise and resumes a late snapshot") {
    const auto rising = watch_changed({}, true, 1000000, timing);
    CHECK(near(watch_raise_at(rising, 1175000, timing), .5f));
    const auto falling = watch_changed(rising, false, 1175000, timing);
    CHECK(near(watch_raise_at(falling, 1175000, timing), .5f));
    CHECK(near(watch_raise_at(falling, 1237500, timing), .25f));
    CHECK(near(watch_raise_at(falling, 2000000, timing), 0.0f));
    CHECK(near(watch_raise_at(rising, 2000000, timing), 1.0f));
    CHECK(near(watch_raise_at(rising, 900000, timing), 0.0f));
}

TEST_CASE("watch acknowledgement adopts the server timeline but preserves a newer local release") {
    game_state game = started_hole();
    game.play = play_mode::online;
    game.online.account_id = 7;
    game.online.server_now = 2000000;
    game.watch = {true, 1100000, 0.0f};
    net_command sent;
    sent.motion = current_motion(game);
    motion_sent(game, sent, 1.0);
    net_motion row = sent.motion;
    row.client_time = 1.0;
    row.watch.changed_at = 1200000;
    game.online.players[7].motion = row;
    reconcile_motion(game, 0.0f);
    CHECK(game.watch.changed_at == 1200000);
    CHECK(near(my_watch_raise(game), 1.0f));

    sent.motion = current_motion(game);
    motion_sent(game, sent, 2.0);
    game.watch = watch_changed(game.watch, false, 2100000, game.tuning.player.watch);
    row.client_time = 2.0;
    game.online.players[7].motion = row;
    reconcile_motion(game, 0.0f);
    CHECK(!game.watch.held);
    CHECK(game.watch.changed_at == 2100000);
    refuse_motion(game);
    CHECK(game.watch.held);
    CHECK(game.watch.changed_at == row.watch.changed_at);
}

TEST_CASE("watch screen is on the opposite wrist, faces the eye raised, and leaves the view lowered") {
    const game_state game = started_hole();
    const auto& tuning = game.tuning;
    const float height = tuning.camera.walking_eye_height;
    const glm::vec3 feet(3, 0, 2);
    for (const bool left_handed : {false, true}) {
        for (const float yaw : {0.0f, .8f, -2.0f}) {
            const glm::vec3 forward = yaw_direction(yaw);
            for (const float pitch : {0.4f, 0.0f, -0.8f, -1.2f, -1.4f}) {
                const eye_view eye{feet + world_up * height, forward * std::cos(pitch) + world_up * std::sin(pitch)};
                const auto pose = watch_pose_at(feet, yaw, height, eye, left_handed, 1.0f,
                    tuning.scale.meters_per_world_unit, timing, golfer_hand_size(tuning));
                const auto rest = watch_pose_at(feet, yaw, height, eye, left_handed, 0.0f,
                    tuning.scale.meters_per_world_unit, timing, golfer_hand_size(tuning));
                CHECK(pose.right == left_handed);
                const float side = glm::dot(pose.hand.wrist - eye.position, yaw_left(forward));
                CHECK(left_handed ? side < 0 : side > 0);
                const glm::vec3 normal = glm::normalize(glm::vec3(pose.frame[2]));
                CHECK(glm::dot(normal, glm::normalize(eye.position - pose.hand.wrist)) > .99f);
                for (const float aspect : {4.0f/3.0f, 16.0f/9.0f, 21.0f/9.0f}) {
                    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), aspect, .03f, 100.0f) *
                        glm::lookAt(eye.position, eye.position + eye.direction, world_up);
                    const auto shown = project_to_screen(vp, glm::vec3(pose.frame[3]));
                    REQUIRE(shown); CHECK(std::abs(shown->x) < .7f); CHECK(std::abs(shown->y) < .9f);
                    // Its top is the screen's top whatever the head's tilt: no spin looking down.
                    const auto top = project_to_screen(vp, glm::vec3(pose.frame[3]) + glm::normalize(glm::vec3(pose.frame[1])) * .02f);
                    REQUIRE(top);
                    const glm::vec2 up_on_screen = glm::normalize(glm::vec2((top->x - shown->x) * aspect, top->y - shown->y));
                    CHECK(up_on_screen.y > .95f);
                    const auto lowered = project_to_screen(vp, glm::vec3(rest.frame[3]));
                    if (pitch == 0.0f) { CHECK(!lowered || std::abs(lowered->x) > 1 || std::abs(lowered->y) > 1); }
                }
            }
        }
    }
}

TEST_CASE("watch leaves walking and address setup unchanged and returns both hands for a swing") {
    game_state checking = started_hole();
    checking.local_unix_ms = 1000;
    game_state plain = checking;
    game_input input; input.forward_held = true;
    update_game(plain, input, .016f);
    input.watch_held = true;
    update_game(checking, input, .016f);
    CHECK(checking.watch.held);
    CHECK(near(checking.player.position, plain.player.position));
    CHECK(near(checking.player.speed, plain.player.speed));
    checking.local_unix_ms = 2000;
    CHECK(near(my_watch_raise(checking), 1.0f));
    enter_addressing(checking);
    const auto setup = sent_setup_of(checking.address.setup);
    update_watch(checking, input);
    CHECK(sent_setup_of(checking.address.setup) == setup);
    CHECK(checking.mode == game_mode::addressing);
    checking.address.meter_elapsed = .01f;
    update_watch(checking, input);
    CHECK(!checking.watch.held); CHECK(my_watch_raise(checking) == 0.0f);
    checking.address.meter_elapsed.reset(); checking.address.swing_elapsed = .1f;
    update_watch(checking, input);
    CHECK(!checking.watch.held); CHECK(my_watch_raise(checking) == 0.0f);
}

TEST_CASE("watch uses the figure's actual arm in first person, in a seat and at address") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const int mode : {0, 1, 2}) {
            game_state game = started_hole();
            game.hand = hand; game.local_unix_ms = 2000;
            game.watch = watch_state{true, 1000000, 0.0f};
            if (mode == 1) {
                game.ride = cart_ride{};
                game.player.position = seat_position(game.cart.pose, cart_seat::driver, game.tuning.cart);
                game.player.yaw = game.cart.pose.yaw;
            }
            if (mode == 2) { enter_addressing(game); }
            const auto data = make_render_data(game, shipped_text_assets(), shipped_content().skills,
                {}, test_props(), 60, true);
            REQUIRE(data.my_figure); REQUIRE(data.my_figure->watch);
            const auto& watch = *data.my_figure->watch;
            CHECK(watch.right == (hand == handedness::left));
            world_marker_batch figure;
            append_remote_avatar(figure, *data.my_figure, data.avatar_eye_height,
                data.ball_visual_radius_meters, test_scene_colors());
            // My own view draws the same figure's forearm (world_marker_batch's my_body).
            world_marker_batch own_view;
            append_remote_avatar(own_view, *data.my_figure, data.avatar_eye_height,
                data.ball_visual_radius_meters, test_scene_colors(), figure_view::own_eyes);
            const auto find_arm = [&](const auto& instances) {
                return std::find_if(instances.begin(), instances.end(), [&](const mesh_instance& limb) {
                    return near(limb.origin, watch.hand.elbow, .0001f) &&
                        near(limb.origin + limb.axis_y, watch.hand.wrist, .0001f);
                });
            };
            const auto& mine = own_view.instances(prop_mesh::cylinder);
            const auto& theirs = figure.instances(prop_mesh::cylinder);
            REQUIRE(find_arm(mine) != mine.end()); REQUIRE(find_arm(theirs) != theirs.end());
            for (const float aspect : {4.0f/3.0f, 16.0f/9.0f, 21.0f/9.0f}) {
                const auto vp = glm::perspective(glm::radians(60.0f), aspect, .05f, 100.0f) *
                    glm::lookAt(data.camera_position, data.camera_target, world_up);
                const auto own = project_to_screen(vp, find_arm(mine)->origin + find_arm(mine)->axis_y);
                const auto other = project_to_screen(vp, find_arm(theirs)->origin + find_arm(theirs)->axis_y);
                REQUIRE(own); REQUIRE(other);
                CHECK(near(own->x, other->x)); CHECK(near(own->y, other->y));
                CHECK(std::abs(own->x) < .9f); CHECK(std::abs(own->y) < 1.0f);
            }
        }
    }
}

TEST_CASE("watch digits are a green font texture on the glass, using the place clock") {
    const auto& text = shipped_text_assets();
    game_state game = started_hole();
    sky_controls clock; clock.pinned_hour = 14.5f;
    const auto time = place_clock_text(text, game, clock, 0);
    CHECK(time.find(':') != std::string::npos);
    play_area area; area.props.push_back({"wristwatch", glm::vec3(0)});
    const auto board = prop_boards(area, test_props(), {time});
    REQUIRE(board.size() == 1U); REQUIRE(board.front().ink);
    CHECK(*board.front().ink == test_props().at("wristwatch").color("digits"));
    const auto face = build_render_hole_signs({}, {}, board, text, test_scene_colors(), test_props().at("wristwatch"), 1);
    REQUIRE(face.signs.size() == 1U); CHECK(face.truncated_text_count == 0U);
    const float glass = test_props().at("wristwatch").point("board_center").z;
    for (const auto& vertex : face.vertices) { CHECK(near(vertex.position.z, glass, .00001f)); }
    const auto& pixels = face.signs.front().face.pixels;
    int green = 0;
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) {
        if (pixels[i+1] > 100 && pixels[i+1] > pixels[i]*2 && pixels[i+1] > pixels[i+2]*2) { ++green; }
    }
    CHECK(green > 10);

    // The widest clocks fill most of the glass's width, whole.
    const prop_board& watch = board.front();
    const int width = prop_board_face_width(watch.half_size, watch.rows);
    for (const char* widest : {"PM 12:00", "AM 10:00"}) {
        overlay_batch digits;
        draw_prop_board_face(digits, text, widest, width, watch.ink, watch.rows, watch.margin);
        CHECK(digits.truncated_text_count == 0U);
        float left = 1.0f;
        float right = -1.0f;
        for (const overlay_vertex& vertex : digits.vertices) {
            left = std::min(left, vertex.position.x);
            right = std::max(right, vertex.position.x);
        }
        CHECK((right - left) * .5f > .85f);
    }
}

TEST_CASE("the watch is worn up the forearm from the hand, square to it, on the skin, its strap round that arm") {
    const game_state game = started_hole();
    const auto& tuning = game.tuning;
    const float height = tuning.camera.walking_eye_height;
    const prop_model& model = test_props().at("wristwatch");
    const glm::vec3 feet(3, 0, 2);
    for (const bool left_handed : {false, true}) {
        for (const float raised : {0.0f, 0.5f, 1.0f}) {
            const glm::vec3 forward = yaw_direction(0.8f);
            const eye_view eye{feet + world_up * height, glm::normalize(forward - world_up * 0.5f)};
            const watch_pose pose = watch_pose_at(feet, 0.8f, height, eye, left_handed, raised,
                tuning.scale.meters_per_world_unit, timing, golfer_hand_size(tuning));
            const glm::vec3 to_hand = glm::normalize(pose.hand.wrist - pose.hand.elbow);
            const glm::vec3 origin(pose.frame[3]);
            const glm::vec3 face = glm::normalize(glm::vec3(pose.frame[2]));
            // Its strap's axis runs along the forearm, the face square to it.
            CHECK(std::abs(glm::dot(glm::normalize(glm::vec3(pose.frame[0])), to_hand)) > .99f);
            CHECK(std::abs(glm::dot(face, to_hand)) < .01f);
            // The case back on the skin: the forearm's middle line under it.
            const glm::vec3 axis = origin - face * pose.wrist_radius;
            const glm::vec3 off_line = (axis - pose.hand.wrist) - to_hand * glm::dot(axis - pose.hand.wrist, to_hand);
            CHECK(glm::length(off_line) < .001f);
            // Up the forearm from the hand by from_wrist_meters, the case clear of the hand.
            const float up_arm = glm::dot(pose.hand.wrist - axis, to_hand);
            CHECK(near(up_arm, timing.from_wrist_meters / tuning.scale.meters_per_world_unit, .001f));
            CHECK(up_arm > .5f * 0.041f);
            // Every strap link round the arm, never in it nor far off it.
            prop_batch batch;
            append_watch_strap(batch, model, pose.frame, pose.wrist_radius);
            const auto& links = batch.instances(false, prop_mesh::quad);
            REQUIRE(links.size() == watch_strap_vertex_count() / prop_mesh_vertex_count(prop_mesh::quad));
            for (const mesh_instance& link : links) {
                const glm::vec3 from_axis = link.origin - axis;
                const float round = glm::length(from_axis - to_hand * glm::dot(from_axis, to_hand));
                CHECK(round > pose.wrist_radius - .001f);
                CHECK(round < pose.wrist_radius + .02f);
            }
        }
    }
}

TEST_CASE("read up close, my watch's strap still looks my arm's thickness, with a compact case") {
    const game_state game = started_hole();
    const auto& tuning = game.tuning;
    const prop_model& model = test_props().at("wristwatch");
    const float magnification = model.number("first_person_magnification");
    const glm::vec3 feet(3, 0, 2);
    const eye_view eye{feet + world_up * tuning.camera.walking_eye_height, glm::normalize(yaw_direction(0.8f) - world_up * 0.5f)};
    const watch_pose pose = watch_pose_at(feet, 0.8f, tuning.camera.walking_eye_height, eye, false, 1.0f,
        tuning.scale.meters_per_world_unit, timing, golfer_hand_size(tuning));
    const float size = read_watch_size(pose, eye.position, magnification);
    CHECK(near(size, magnification, .01f));
    prop_batch batch;
    append_watch_strap(batch, model, pose.frame, pose.wrist_radius);
    // Every link stays around the physical arm, including its hidden underside.
    const glm::vec3 face = glm::normalize(glm::vec3(pose.frame[2]));
    const glm::vec3 axis = glm::vec3(pose.frame[3]) - face * pose.wrist_radius;
    const glm::vec3 to_hand = glm::normalize(pose.hand.wrist - pose.hand.elbow);
    for (const mesh_instance& link : batch.instances(false, prop_mesh::quad)) {
        const glm::vec3 seen = link.origin;
        const glm::vec3 from_axis = seen - axis;
        const float round = glm::length(from_axis - to_hand * glm::dot(from_axis, to_hand));
        CHECK(round > pose.wrist_radius - .001f);
        CHECK(round < pose.wrist_radius + .02f);
    }

}

TEST_CASE("raising my watch, the forearm rolls thumb over the top, wherever I look, and the watch stays put on it") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const float pitch : {0.6f, 0.0f, -0.4f, -0.8f, -1.2f}) {
            for (const float yaw : {0.0f, 2.4f}) {
                game_state game = started_hole();
                game.hand = hand;
                game.player.yaw = yaw;
                game.look.pitch = pitch;
                const auto data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
                REQUIRE(data.my_figure);
                std::optional<watch_pose> before;
                float highest_thumb = -1.0f;
                for (int step = 1; step <= 40; ++step) {
                    const watch_pose pose = watch_pose_for(*data.my_figure, my_watch_eye(game), static_cast<float>(step) / 40.0f, game.tuning);
                    // The hand blocks' thumb is the pose's own side of the hand.
                    highest_thumb = std::max(highest_thumb, pose.hand.thumb_side.y);
                    // Looking level it ends below the watch, but only by way of the top.
                    CHECK((highest_thumb > 0.5f || pose.hand.thumb_side.y > -0.5f));
                    if (before) {
                        CHECK(glm::dot(pose.hand.facing, before->hand.facing) > 0.9f);
                        CHECK(glm::dot(glm::normalize(glm::vec3(pose.frame[1])), glm::normalize(glm::vec3(before->frame[1]))) > 0.9f);
                    }
                    before = pose;
                }
                CHECK(highest_thumb > 0.5f);
            }
        }
    }
}

TEST_CASE("read in first person, my watch's case never goes into my forearm on the way up") {
    const game_state game = started_hole();
    const auto& tuning = game.tuning;
    const float magnification = test_props().at("wristwatch").number("first_person_magnification");
    const glm::vec3 feet(3, 0, 2);
    for (const bool left_handed : {false, true}) {
        for (const float pitch : {0.0f, -0.5f, -1.0f}) {
            const glm::vec3 forward = yaw_direction(0.8f);
            const eye_view eye{feet + world_up * tuning.camera.walking_eye_height, forward * std::cos(pitch) + world_up * std::sin(pitch)};
            for (int step = 0; step <= 20; ++step) {
                const float raised = static_cast<float>(step) / 20.0f;
                const watch_pose pose = watch_pose_at(feet, 0.8f, tuning.camera.walking_eye_height, eye, left_handed, raised,
                    tuning.scale.meters_per_world_unit, timing, golfer_hand_size(tuning));
                const glm::vec3 case_back(read_watch_frame(pose, eye.position, magnification)[3]);
                const glm::vec3 along = pose.hand.wrist - pose.hand.elbow;
                const float t = std::clamp(glm::dot(case_back - pose.hand.elbow, along) / glm::dot(along, along), 0.0f, 1.0f);
                CHECK(glm::length(case_back - (pose.hand.elbow + along * t)) > pose.wrist_radius - .001f);
            }
        }
    }
}
