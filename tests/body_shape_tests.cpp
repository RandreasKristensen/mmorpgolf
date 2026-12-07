#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "game/address_play.h"
#include "game/body_shape.h"
#include "game/carried_clubs.h"
#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/hud_overlay.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

TEST_CASE("height extremes stand to the same clubs with the ball visible through the figure's actual eyes") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        for (const char* id : {"driver", "seven_iron", "putter"}) {
            game_state state = started_hole();
            state.hand = hand;
            apply_carried_clubs(state, club_inventory{{id}, 0});
            enter_addressing(state);
            const club_definition& club = *club_in_hand(state);
            const shot_setup setup = state.address.setup;
            const shot_preview before = preview_shot(state, setup);
            const auto short_pose = posture_at_address(club.spec, golfer_scale(min_height_cm, state.tuning), state.tuning);
            const auto tall_pose = posture_at_address(club.spec, golfer_scale(max_height_cm, state.tuning), state.tuning);
            CHECK(short_pose.stance_meters > tall_pose.stance_meters);
            CHECK(short_pose.shaft_degrees < tall_pose.shaft_degrees);
            CHECK(short_pose.bend_radians < tall_pose.bend_radians);
            for (const int height : {min_height_cm, max_height_cm}) {
                state.height_cm = height;
                state.address.look = down_look(state.tuning.camera);
                const float scale = my_golfer_scale(state);
                const address_stance stance = stance_at_address(state.area, setup, club.spec, scale, state.tuning);
                const address_posture pose = posture_at_address(club.spec, scale, state.tuning);
                const glm::vec3 bent = bent_at_hips(figure_eye, pose.bend_radians) *
                    (standard_height_meters(state.tuning) * scale / state.tuning.scale.meters_per_world_unit);
                const glm::vec3 eyes = stance.position + world_up * bent.y + yaw_direction(stance.facing) * bent.z;
                const eye_view camera = my_address_eye(state);
                CHECK(near(camera.position, eyes, 0.0001f));
                for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
                    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f) *
                        glm::lookAt(camera.position, camera.position + camera.direction, world_up);
                    const auto ball = project_to_screen(vp, setup.ball_start);
                    REQUIRE(ball);
                    CHECK(std::abs(ball->x) < 0.95f);
                    CHECK(std::abs(ball->y) < 0.95f);
                }
                const shot_preview after = preview_shot(state, setup);
                CHECK(after.line == before.line);
            }
        }
    }
}
