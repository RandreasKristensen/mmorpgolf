#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "game/watch_action.h"
#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/compass_pose.h"
#include "renderer/dap_pose.h"
#include "renderer/figure_arms.h"
#include "renderer/hud_overlay.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <cmath>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// Where the needle's north end points in the world, level.
glm::vec3 needle_north(const compass_pose& pose) {
    const glm::mat4 needle = pose.frame * compass_needle_pose(pose.frame).frame;
    return safe_normalize(horizontal(glm::vec3(needle * glm::vec4(0.0f, 1.0f, 0.0f, 0.0f))), glm::vec3(1.0f, 0.0f, 0.0f));
}
}

TEST_CASE("holding N raises my compass in the hand without the clubs, flat, below the middle of the view") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state game = started_hole();
        game.hand = hand;
        game.local_unix_ms = 1000;
        game_input input;
        input.compass_held = true;
        update_game(game, input, 0.016f);
        CHECK(game.compass.held);
        game.local_unix_ms = 3000;
        CHECK(near(my_compass_raise(game), 1.0f));

        const render_data data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
        REQUIRE(data.my_figure);
        REQUIRE(data.my_figure->compass);
        const compass_pose& compass = *data.my_figure->compass;
        CHECK(compass.right == (hand == handedness::left));
        // Flat in the palm, the face up, the palm up under it.
        CHECK(glm::dot(safe_normalize(glm::vec3(compass.frame[2]), glm::vec3(0.0f)), world_up) > 0.99f);
        CHECK(glm::dot(compass.hand.facing, world_up) > 0.99f);
        const glm::vec3 at(compass.frame[3]);
        CHECK(at.y < compass.hand.palm.y + 0.1f);
        CHECK(at.y > compass.hand.palm.y);
        // To the side of its hand, in front of me.
        const glm::vec3 forward = yaw_direction(game.player.yaw);
        const float leftwards = glm::dot(at - data.camera_position, yaw_left(forward));
        CHECK((hand == handedness::right ? leftwards > 0.0f : leftwards < 0.0f));
        CHECK(glm::dot(at - data.camera_position, forward) > 0.0f);
        // On screen, below the middle, at every aspect.
        for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
            const glm::mat4 vp = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f) *
                glm::lookAt(data.camera_position, data.camera_target, world_up);
            const auto seen = project_to_screen(vp, at);
            REQUIRE(seen);
            CHECK(std::abs(seen->x) < 0.6f);
            CHECK(seen->y < 0.0f);
            CHECK(seen->y > -0.9f);
        }
        // The arm reaches the hand under it.
        CHECK(glm::length(compass.hand.wrist - compass.hand.elbow) > 0.0f);
        CHECK(near(compass.hand.palm, compass.hand.wrist + compass.hand.fingers * (0.5f * golfer_hand_size(game.tuning).palm.y), 0.0001f));
    }
}

TEST_CASE("looking as far down as I can, the compass and a cart I lift never turn the view over") {
    game_state game = started_hole();
    game.look.pitch = -game.tuning.player.max_look_pitch;
    game.local_unix_ms = 3000;
    game.compass = watch_state{true, 1000000, 0.0f};
    REQUIRE(near(my_compass_raise(game), 1.0f));
    const auto ahead = [&](const glm::vec3& from, const glm::vec3& to) { return glm::dot(to - from, yaw_direction(game.player.yaw)); };
    const camera_view view = live_camera_view(game, 60.0f);
    CHECK(ahead(view.position, view.target) > 0.0f);
    render_remote_avatar lifting;
    lifting.yaw = game.player.yaw;
    lifting.push = view.position;
    lifting.push_bend = 1.2f;
    const eye_pose eyes = push_eyes(lifting, 1.6f, view.position, view.target);
    CHECK(ahead(eyes.position, eyes.target) > 0.0f);
}

TEST_CASE("my compass's needle points north whichever way I face and look") {
    const game_state game = started_hole();
    const auto& tuning = game.tuning;
    const float height = tuning.camera.walking_eye_height;
    const glm::vec3 feet(3.0f, 0.0f, 2.0f);
    for (const float yaw : {0.0f, 0.8f, -2.0f, 3.0f}) {
        const glm::vec3 forward = yaw_direction(yaw);
        for (const float pitch : {0.2f, -0.5f}) {
            const eye_view eye{feet + world_up * height, forward * std::cos(pitch) + world_up * std::sin(pitch)};
            swing_arm_pose rest;
            rest.shoulder = feet + world_up * (height * 0.8f);
            rest.wrist = feet + world_up * (height * 0.45f);
            rest.elbow = 0.5f * (rest.shoulder + rest.wrist);
            for (const float raised : {0.5f, 1.0f}) {
                const compass_pose pose = compass_pose_at(yaw, height, eye, true, raised, tuning.scale.meters_per_world_unit,
                                                          tuning.player.compass, golfer_hand_size(tuning), rest, std::nullopt);
                CHECK(glm::length(needle_north(pose) - glm::vec3(0.0f, 0.0f, -1.0f)) < 0.001f);
            }
        }
    }
}

TEST_CASE("the compass comes down for a swing and while both hands push a cart") {
    game_state game = started_hole();
    game.local_unix_ms = 1000;
    game_input input;
    input.compass_held = true;
    update_compass(game, input);
    CHECK(game.compass.held);
    enter_addressing(game);
    game.address.meter_elapsed = 0.01f;
    update_compass(game, input);
    CHECK(!game.compass.held);
    CHECK(my_compass_raise(game) == 0.0f);
    game.address.meter_elapsed.reset();
    update_compass(game, input);
    CHECK(game.compass.held);
    game.righting = cart_righting{};
    update_compass(game, input);
    CHECK(!game.compass.held);
}

TEST_CASE("the watch and the compass take turns in the same hand, the watch first") {
    game_state game = started_hole();
    game.local_unix_ms = 1000;
    game_input input;
    input.compass_held = true;
    update_watch(game, input);
    update_compass(game, input);
    game.local_unix_ms = 3000;
    REQUIRE(near(my_compass_raise(game), 1.0f));
    input.watch_held = true;
    for (int i = 0; i < 120; ++i) {
        game.local_unix_ms += 16;
        update_watch(game, input);
        update_compass(game, input);
        CHECK(!(my_watch_raise(game) > 0.0f && my_compass_raise(game) > 0.0f));
    }
    CHECK(near(my_watch_raise(game), 1.0f));
    CHECK(!game.compass.held);
}

TEST_CASE("the watch stays on its wrist all the way as the same arm raises the compass and lowers it") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state game = started_hole();
        game.hand = hand;
        const std::size_t side = hand == handedness::right ? 0U : 1U;
        game.local_unix_ms = 1000;
        game_input input;
        float highest = -1.0e9f;
        float lowest = 1.0e9f;
        for (int i = 0; i < 100; ++i) {
            input.compass_held = i < 60;
            game.local_unix_ms += 16;
            update_watch(game, input);
            update_compass(game, input);
            const render_data data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
            REQUIRE(data.my_figure);
            REQUIRE(data.my_figure->watch);
            const render_remote_avatar& me = *data.my_figure;
            const figure_arm arm = figure_arms(me, data.avatar_eye_height * me.scale, data.ball_visual_radius_meters)[side];
            const glm::vec3 along = safe_normalize(arm.wrist - arm.elbow, world_up);
            const glm::vec3 at(me.watch->frame[3]);
            const float up_arm = glm::dot(arm.wrist - at, along);
            CHECK(near(up_arm, game.tuning.player.watch.from_wrist_meters / game.tuning.scale.meters_per_world_unit, 0.001f));
            CHECK(near(glm::length(at - arm.wrist + along * up_arm), me.watch->wrist_radius, 0.001f));
            if (me.compass && me.compass->raised >= 1.0f) {
                // On the back of the wrist: under it, the palm up.
                CHECK(glm::dot(safe_normalize(glm::vec3(me.watch->frame[2]), world_up), me.compass->hand.facing) < -0.7f);
            }
            highest = std::max(highest, at.y);
            lowest = std::min(lowest, at.y);
        }
        CHECK(highest - lowest > 0.3f);
    }
}
