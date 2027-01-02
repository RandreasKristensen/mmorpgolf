#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "game/address_view.h"
#include "game/body_shape.h"
#include "game/cart_seats.h"
#include "game/golf_cart.h"
#include "game/seat_look.h"
#include "game/seated_body.h"
#include "physics/vector_math.h"
#include "renderer/cart_batch.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/world_marker_batch.h"

#include <algorithm>
#include <cmath>

namespace {
game_state seated_game(const int height_cm, const cart_seat seat) {
    game_state game = started_hole();
    game.height_cm = height_cm;
    game.ride = cart_ride{};
    game.ride->seat = seat;
    game.player.position = seat_position(game.cart.pose, seat, game.tuning.cart);
    game.player.yaw = seat_yaw(game.cart.pose, seat);
    return game;
}

render_data seated_frame(const game_state& game) {
    return make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
}

// The figure's drawn heights over the ground under the seat.
glm::vec2 drawn_span(const render_data& data) {
    world_marker_batch batch;
    append_remote_avatar(batch, *data.my_figure, data.avatar_eye_height * data.my_figure->scale, 0.02f, test_scene_colors());
    glm::vec2 span(1000.0f, -1000.0f);
    for (const world_marker_vertex& vertex : batch.instanced_vertices()) {
        const float y = vertex.position.y - data.my_figure->position.y;
        span = glm::vec2(std::min(span.x, y), std::max(span.y, y));
    }
    return span;
}
}

TEST_CASE("seated body: at every height, in every seat and looking back, a golfer is under the roof and over the floor") {
    for (int height = min_height_cm; height <= max_height_cm; height += 10) {
        for (const cart_seat seat : cart_seats) {
            for (const int side : {0, 1, -1}) {
                game_state game = seated_game(height, seat);
                if (side != 0) {
                    game.ride->look = seat_look{side, 1.0f};
                    game.look.head_yaw = 3.0f * static_cast<float>(side);
                }
                const render_data data = seated_frame(game);
                REQUIRE(data.my_figure);
                const cart_tuning& cart = game.tuning.cart;
                const glm::vec2 span = drawn_span(data);
                CHECK(span.y < cart.roof_underside_meters);
                CHECK(span.x > cart.floor_height_meters - 0.01f);
                // Sat on the cushion, not over or in it.
                const float h = data.avatar_eye_height * data.my_figure->scale * figure_height_scale;
                CHECK(near(data.my_figure->sitting.hip.y * h - 0.06f * h, cart.seat_height_meters, 0.005f));
                // My eyes are in my head, under the roof.
                const glm::vec3 eye = data.camera_position - data.my_figure->position;
                CHECK(eye.y < cart.roof_underside_meters - 0.08f);
                CHECK(eye.y < span.y);
                CHECK(eye.y > span.y - 0.15f * h);
                // Leaning forward over the lap, looking back too: never back through the seat back.
                const glm::vec3 forward = yaw_direction(data.my_figure->yaw);
                CHECK(glm::dot(eye, forward) > data.my_figure->sitting.hip.z * h - 0.001f);
                // A hand on the wheel or over the seat back is at its own arm's end.
                const float reach = glm::length(figure_hanging_hand - figure_shoulder) * h;
                for (const figure_arm& arm : figure_arms(*data.my_figure, data.avatar_eye_height * data.my_figure->scale, 0.02f)) {
                    CHECK((!arm.bent || glm::length(arm.wrist - arm.shoulder) < reach * 1.05f));
                }
            }
        }
    }
}

TEST_CASE("seated body: a tall golfer hunches rather than shrinks, one who fits sits up, and short legs hang off the cushion") {
    const game_tuning& tuning = started_hole().tuning;
    const auto at = [&](const int height) { return posture_seated(golfer_scale(height, tuning), tuning); };
    const auto leg = [](const seated_posture& p) { return glm::length(p.knee - p.hip) + glm::length(p.foot - p.knee); };
    CHECK(at(178).lean == 0.0f);
    CHECK(at(150).lean == 0.0f);
    CHECK(at(190).lean > 0.0f);
    CHECK(at(210).lean > at(190).lean);
    CHECK(at(210).lean < glm::radians(45.0f));
    // Legs are the same share of every height, but for the spread knees.
    CHECK(near(leg(at(140)), leg(at(178)), 0.005f));
    CHECK(near(leg(at(210)), leg(at(178)), 0.02f));
    CHECK(at(210).knee.y > at(210).hip.y + 0.01f);
    const float short_h = 1.4f;
    CHECK(at(140).foot.y * short_h - 0.05f * short_h > tuning.cart.floor_height_meters + 0.02f);
    // The arms keep their length whatever the posture: shoulder to shoulder and to the hips.
    for (const int height : {140, 178, 210}) {
        const seated_posture p = at(height);
        CHECK(near(glm::length(seated_point(figure_shoulder, p, 0.0f) - glm::vec3(0.0f, p.hip.y + 0.01f, p.hip.z)),
                   glm::length(figure_shoulder - glm::vec3(0.0f, figure_hip_height, 0.0f)), 0.001f));
    }
}

TEST_CASE("seated body: every height's hands hold the wheel at the ends of their own arms") {
    for (int height = min_height_cm; height <= max_height_cm; height += 10) {
        const game_state game = seated_game(height, cart_seat::driver);
        const render_data data = seated_frame(game);
        REQUIRE(data.my_figure);
        const float h = data.avatar_eye_height * data.my_figure->scale * figure_height_scale;
        const float reach = glm::length(figure_hanging_hand - figure_shoulder) * h;
        for (const figure_arm& arm : figure_arms(*data.my_figure, data.avatar_eye_height * data.my_figure->scale, 0.02f)) {
            CHECK(glm::length(arm.wrist - arm.shoulder) < reach * 1.03f);
            CHECK(arm.round_bar == 1.0f);
        }
    }
}

TEST_CASE("seated body: stepping into the seat takes my eyes down to it without a jump") {
    game_state game = seated_game(max_height_cm, cart_seat::driver);
    const float sat = seated_frame(game).camera_position.y;
    game.ride->step = cart_step{game.player.position, game.player.yaw, 0.0f, true, cart_seat::driver};
    float before = seated_frame(game).camera_position.y;
    CHECK(before > sat + 0.15f);
    const float seconds = game.tuning.cart.step_seconds;
    for (int k = 1; k <= 60; ++k) {
        game.ride->step->elapsed = seconds * static_cast<float>(k) / 60.0f;
        const float now = seated_frame(game).camera_position.y;
        CHECK(now <= before + 0.0001f);
        CHECK(before - now < 0.02f);
        before = now;
    }
    CHECK(near(before, sat, 0.001f));
}

TEST_CASE("seated body: the cart's seat, floor and roof heights are its model's") {
    const cart_tuning& cart = started_hole().tuning.cart;
    const prop_model& model = test_props().at("golf_cart");
    prop_batch batch;
    append_cart_model(batch, render_cart{}, model, test_scene_colors());
    float roof = 1000.0f;
    float cushion = 1000.0f;
    float mat = -1000.0f;
    for (const prop_vertex& vertex : batch.opaque_vertices()) {
        if (vertex.color == model.color("canopy")) { roof = std::min(roof, vertex.position.y); }
        if (vertex.color == model.color("seat")) { cushion = std::min(cushion, vertex.position.y); }
        if (vertex.color == model.color("mat")) { mat = std::max(mat, vertex.position.y); }
    }
    CHECK(near(roof, cart.roof_underside_meters, 0.02f));
    // The cushion is a tenth of a metre thick and gives a little under someone.
    CHECK(near(cushion + 0.1f, cart.seat_height_meters, 0.03f));
    CHECK(near(mat, cart.floor_height_meters, 0.02f));
}

TEST_CASE("a cigarette's lit end is no thicker than the cigarette") {
    const prop_model& model = test_props().at("cigarette");
    prop_batch batch;
    append_prop_model(batch, model, glm::mat4(1.0f), test_scene_colors().glow);
    float paper = 0.0f;
    float ember = 0.0f;
    for (const prop_vertex& vertex : batch.opaque_vertices()) {
        const float out = std::hypot(vertex.position.x, vertex.position.y);
        if (vertex.color == model.color("paper")) { paper = std::max(paper, out); }
        if (vertex.color == model.color("ember_dim")) { ember = std::max(ember, out); }
    }
    CHECK(ember > 0.0f);
    CHECK(ember <= paper);
}
