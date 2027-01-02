#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "game/golf_cart.h"
#include "game/seat_look.h"
#include "physics/vector_math.h"
#include "renderer/cart_batch.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/hud_overlay.h"
#include "renderer/remote_avatar_batch.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
const seat_look_tuning tuning{100.0f, 75.0f, 25.0f, 40.0f, 0.3f, 0.2f};
constexpr float dt = 1.0f / 60.0f;

// The look after following `yaws` (the view from the seat's facing, unwrapped
// as the mouse turns it), one frame each; every frame's look in `seen`.
seat_look follow(seat_look look, const std::vector<float>& yaws, std::vector<seat_look>& seen, const float step = dt) {
    for (const float yaw : yaws) {
        look = step_seat_look(look, wrap_angle(yaw), step, tuning);
        seen.push_back(look);
    }
    return look;
}

std::vector<float> sweep(const float from, const float to, const float per_frame) {
    std::vector<float> yaws;
    const int frames = static_cast<int>(std::ceil(std::abs(to - from) / per_frame));
    for (int i = 0; i <= frames; ++i) { yaws.push_back(from + (to - from) * static_cast<float>(i) / static_cast<float>(frames)); }
    return yaws;
}

// The arms only ever change side through sat forward, and the pose never jumps.
void check_handovers(const std::vector<seat_look>& seen) {
    for (std::size_t i = 1; i < seen.size(); ++i) {
        if (seen[i].side != seen[i - 1].side) {
            CHECK(seen[i - 1].progress <= 0.25f);
            CHECK(seen[i].progress <= 0.05f);
        }
        const seat_look_pose before = seat_look_pose_at(seen[i - 1], tuning);
        const seat_look_pose after = seat_look_pose_at(seen[i], tuning);
        CHECK(std::abs(after.twist - before.twist) < 0.1f);
        CHECK(std::abs(after.plant - before.plant) < 0.3f);
    }
}

std::vector<int> sides_of(const std::vector<seat_look>& seen) {
    std::vector<int> sides;
    for (const seat_look& look : seen) {
        if (sides.empty() || sides.back() != look.side) { sides.push_back(look.side); }
    }
    return sides;
}
}

TEST_CASE("seat look: a full turn either way looks over one shoulder, then hands over behind, then faces forward") {
    for (const float way : {1.0f, -1.0f}) {
        std::vector<seat_look> seen;
        const seat_look end = follow({}, sweep(0.0f, way * glm::two_pi<float>(), 0.02f), seen);
        // Counterclockwise (left) first over the left shoulder; clockwise over the right.
        const int first = way > 0.0f ? 1 : -1;
        CHECK(sides_of(seen) == (std::vector<int>{0, first, -first, 0}));
        check_handovers(seen);
        CHECK(end.side == 0);
        // Planted on the first side before the handover began.
        CHECK(std::any_of(seen.begin(), seen.end(), [first](const seat_look& look) { return look.side == first && look.progress == 1.0f; }));
    }
}

TEST_CASE("seat look: small looks round directly behind never swap the arms") {
    std::vector<seat_look> seen;
    seat_look look = follow({}, sweep(0.0f, 2.9f, 0.02f), seen);
    look = follow(look, std::vector<float>(60, 2.9f), seen);
    REQUIRE(look.side == 1);
    REQUIRE(look.progress == 1.0f);
    seen.clear();
    // Back and forth across directly behind, by less than the crossing margin.
    std::vector<float> wobble;
    for (int i = 0; i < 600; ++i) { wobble.push_back(glm::pi<float>() + 0.35f * std::sin(static_cast<float>(i) * 0.05f)); }
    look = follow(look, wobble, seen);
    for (const seat_look& frame : seen) {
        CHECK(frame.side == 1);
        CHECK(frame.progress == 1.0f);
    }
    // Further across, the right shoulder takes over.
    look = follow(look, sweep(glm::pi<float>(), glm::pi<float>() + 0.6f, 0.01f), seen);
    look = follow(look, std::vector<float>(60, glm::pi<float>() + 0.6f), seen);
    CHECK(look.side == -1);
    CHECK(look.progress == 1.0f);
    check_handovers(seen);
}

TEST_CASE("seat look: reversing during a handover goes back to the first shoulder without touching the other") {
    std::vector<seat_look> seen;
    seat_look look = follow({}, std::vector<float>(60, 2.6f), seen);
    REQUIRE(look.side == 1);
    REQUIRE(look.progress == 1.0f);
    // Across behind: the left hand lifts...
    look = follow(look, std::vector<float>(8, glm::pi<float>() + 0.8f), seen);
    CHECK(look.side == 1);
    CHECK(look.progress < 1.0f);
    CHECK(look.progress > 0.0f);
    // ...and back again before it let go: it plants again on the left.
    look = follow(look, std::vector<float>(60, 2.6f), seen);
    CHECK(look.side == 1);
    CHECK(look.progress == 1.0f);
    CHECK(std::none_of(seen.begin(), seen.end(), [](const seat_look& frame) { return frame.side == -1; }));
    check_handovers(seen);
}

TEST_CASE("seat look: a fast turn still lets go before the other arm reaches, and looking forward returns the arm") {
    std::vector<seat_look> seen;
    // A whip from over the left shoulder to over the right in two frames.
    seat_look look = follow({}, std::vector<float>(60, 2.4f), seen);
    look = follow(look, {-2.4f, -2.4f}, seen);
    look = follow(look, std::vector<float>(120, -2.4f), seen);
    CHECK(look.side == -1);
    CHECK(look.progress == 1.0f);
    CHECK(sides_of(seen) == (std::vector<int>{1, -1}));
    // Frames longer than the whole movement still let go first: one frame back
    // to sat forward, the next planted on the other side.
    std::vector<seat_look> long_frames;
    look = follow(look, {2.4f, 2.4f}, long_frames, 1.0f);
    REQUIRE(long_frames.size() == 2U);
    CHECK(long_frames[0].side == 1);
    CHECK(long_frames[0].progress == 0.0f);
    CHECK(long_frames[1].progress == 1.0f);
    // Looking forward again, back to the driving pose.
    look = follow(look, std::vector<float>(60, 0.2f), seen);
    CHECK(look.side == 0);
    CHECK(look.progress == 0.0f);
    CHECK(seat_look_pose_at(look, tuning).twist == 0.0f);
    // Between the thresholds nothing starts from sat forward.
    CHECK(step_seat_look({}, glm::radians(90.0f), dt, tuning).side == 0);
}

TEST_CASE("seat look: the hand on the side turned to rests on the seat back's top on the turned body's side") {
    for (const cart_seat seat : {cart_seat::driver, cart_seat::passenger}) {
        for (const int side : {1, -1}) {
            game_state game = started_hole();
            game.ride = cart_ride{};
            game.ride->seat = seat;
            game.ride->look = seat_look{side, 1.0f};
            game.player.position = seat_position(game.cart.pose, seat, game.tuning.cart);
            game.player.yaw = game.cart.pose.yaw;
            // Looking back and down at the seat back.
            game.look.head_yaw = static_cast<float>(side) * glm::radians(175.0f);
            game.look.pitch = -0.6f;
            const auto data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
            REQUIRE(data.my_figure);
            const render_remote_avatar& me = *data.my_figure;
            REQUIRE(me.seat_back_wrists);
            const std::size_t planted = side == 1 ? 0U : 1U;
            const std::size_t other = 1U - planted;
            REQUIRE(me.hands[planted]);
            REQUIRE(me.hands[other]);
            const dap_hand_pose& hand = *me.hands[planted];
            // On the seat back's top, palm down, behind the seat and to that side of it.
            CHECK(near(hand.wrist, (*me.seat_back_wrists)[planted], 0.001f));
            CHECK(hand.facing.y < -0.7f);
            const glm::vec3 forward = yaw_direction(game.cart.pose.yaw);
            const glm::vec3 seat_middle = seat_position(game.cart.pose, seat, game.tuning.cart);
            CHECK(glm::dot(hand.wrist - seat_middle, forward) < 0.0f);
            // On that side of my body as turned round: turning right, the
            // right hand on the cart's left of my seat; turning left, the left
            // hand on its right. Never across behind the other seat.
            CHECK(wanted_seat_look_side({}, static_cast<float>(side) * glm::radians(165.0f), game.tuning.cart.look_back) == side);
            const float aside = glm::dot(hand.wrist - seat_middle, yaw_left(forward)) * static_cast<float>(side);
            CHECK(aside < -0.1f);
            CHECK(aside > -0.35f);
            // The other hand stays forward, in the lap or, at the wheel, on its top.
            CHECK(glm::dot(me.hands[other]->wrist - seat_middle, forward) > 0.0f);
            if (seat == cart_seat::driver) {
                REQUIRE(data.carts.size() == 1U);
                const auto top = cart_wheel_grips(data.carts[0], test_props().at(data.carts[0].model), {1.0f, 1.0f});
                CHECK(glm::length(me.hands[other]->wrist - top[other].point) < 0.13f);
            }
            // Turned round, the arm reaches in front of the chest to the seat
            // back, the elbow below the hand: never behind the back.
            const figure_arm reaching =
                figure_arms(me, data.avatar_eye_height * me.scale, data.ball_visual_radius_meters)[planted];
            const glm::vec3 chest = yaw_direction(game.player.yaw + me.look_back.twist);
            CHECK(glm::dot(reaching.elbow - reaching.shoulder, chest) > 0.0f);
            CHECK(glm::dot(reaching.wrist - reaching.shoulder, chest) > 0.0f);
            CHECK(reaching.elbow.y < reaching.wrist.y - 0.05f);
            // The torso turns towards it; the head follows the view further.
            CHECK(me.look_back.twist * static_cast<float>(side) > 0.0f);
            CHECK(std::abs(me.head_yaw) > std::abs(me.look_back.twist));
            // My own view draws the forearm that ends at it.
            world_marker_batch own_view;
            append_remote_avatar(own_view, me, data.avatar_eye_height, data.ball_visual_radius_meters, test_scene_colors(),
                figure_view::own_eyes);
            const auto& limbs = own_view.instances(prop_mesh::cylinder);
            CHECK(std::any_of(limbs.begin(), limbs.end(),
                [&](const mesh_instance& limb) { return near(limb.origin + limb.axis_y, hand.wrist, 0.0001f); }));
            // Turned round to the right the hand is on the screen's right; to
            // the left, on its left.
            for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
                const glm::mat4 view_proj = glm::perspective(glm::radians(60.0f), aspect, 0.05f, 100.0f) *
                    glm::lookAt(data.camera_position, data.camera_target, world_up);
                const auto on_screen = project_to_screen(view_proj, hand.palm);
                REQUIRE(on_screen);
                CHECK(std::abs(on_screen->x) < 1.0f);
                CHECK(std::abs(on_screen->y) < 1.0f);
                CHECK(on_screen->x * static_cast<float>(side) < 0.0f);
                // My forearm comes up to it from below.
                const auto elbow_on_screen = project_to_screen(view_proj, reaching.elbow);
                CHECK((!elbow_on_screen || elbow_on_screen->y < on_screen->y));
            }
        }
    }
}

TEST_CASE("hands: every arm ends in a hand, walking, seated and in a mirror, but at address the grip holds them") {
    game_state game = started_hole();
    auto data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
    REQUIRE(data.my_figure);
    for (std::size_t i = 0; i < 2; ++i) {
        const auto& hand = data.my_figure->hands[i];
        REQUIRE(hand);
        // A fist hanging at my side, its palm towards me; my club hand closed round the club.
        CHECK(hand->fingers.y < -0.9f);
        CHECK((data.my_figure->held_bars[i] ? hand->grip > 0.3f : hand->grip == 1.0f));
    }
    // The hanging hands are the arms' ends.
    const std::array<figure_arm, 2> arms = figure_arms(*data.my_figure, data.avatar_eye_height * data.my_figure->scale,
        data.ball_visual_radius_meters);
    CHECK(near(data.my_figure->hands[0]->wrist, arms[0].wrist, 0.0001f));
    CHECK(near(data.my_figure->hands[1]->wrist, arms[1].wrist, 0.0001f));
    CHECK(glm::dot(data.my_figure->hands[0]->wrist - data.my_figure->hands[1]->wrist, yaw_left(yaw_direction(game.player.yaw))) > 0.0f);

    game.ride = cart_ride{};
    game.player.position = seat_position(game.cart.pose, cart_seat::driver, game.tuning.cart);
    game.player.yaw = game.cart.pose.yaw;
    // At the wheel each fist closes round the rim: the palm against it, the
    // fingers past it and curled back round, so the rim runs through the fist
    // and no part of the hand. Held straight the palm faces the hub and the
    // fingers point away from me; as the wheel turns each fist rolls round
    // the rim in line with its forearm, so the wrist stays straight even
    // across the top. The forearm ends where the hand starts.
    for (const float steer : {0.0f, 1.0f, -1.0f}) {
        game.cart.steer = steer;
        data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
        REQUIRE(data.my_figure);
        REQUIRE(data.my_figure->wheel_hands);
        REQUIRE(data.carts.size() == 1U);
        const auto grips = cart_wheel_grips(data.carts[0], test_props().at(data.carts[0].model));
        const std::array<figure_arm, 2> held = figure_arms(*data.my_figure, data.avatar_eye_height * data.my_figure->scale,
            data.ball_visual_radius_meters);
        for (std::size_t i = 0; i < 2; ++i) {
            REQUIRE(data.my_figure->hands[i]);
            const dap_hand_pose& hand = *data.my_figure->hands[i];
            const cart_wheel_grip& grip = grips[i];
            // Where it holds the rim: its grip, or slid back along the rim
            // from a grip turned out of the arm's reach, never out of reach.
            const glm::vec3 across_face = hand.palm - grip.hub - grip.towards_driver * glm::dot(hand.palm - grip.hub, grip.towards_driver);
            const glm::vec3 outward = glm::normalize(across_face);
            const glm::vec3 held_at = grip.hub + outward * grip.wheel_radius;
            const float reach = glm::length(figure_hanging_hand - figure_shoulder) * data.avatar_eye_height * data.my_figure->scale *
                figure_height_scale;
            CHECK(glm::length(hand.wrist - hand.shoulder) <= reach + 0.001f);
            if (steer == 0.0f) { CHECK(near(held_at, grip.point, 0.005f)); }
            const glm::vec3 along_rim = glm::normalize(glm::cross(grip.towards_driver, outward));
            CHECK(std::abs(glm::dot(hand.fingers, along_rim)) < 0.05f);
            CHECK(std::abs(glm::dot(hand.facing, along_rim)) < 0.05f);
            if (steer == 0.0f) {
                CHECK(glm::dot(hand.facing, -outward) > 0.9f);
                CHECK(glm::dot(hand.fingers, -grip.towards_driver) > 0.9f);
            }
            const glm::vec3 forearm = hand.wrist - hand.elbow;
            CHECK(glm::dot(glm::normalize(forearm - along_rim * glm::dot(forearm, along_rim)), hand.fingers) > 0.99f);
            // The thumb along the rim towards its top.
            CHECK(glm::dot(hand.thumb_side, along_rim) * (i == 0U ? -1.0f : 1.0f) > 0.95f);
            const auto blocks = dap_hand_blocks(hand);
            for (const dap_hand_block& block : blocks) {
                const glm::vec3 off = held_at - block.centre;
                const bool inside = std::abs(glm::dot(off, block.across)) < block.half.x + 0.5f * grip.rim_radius &&
                    std::abs(glm::dot(off, block.along)) < block.half.y + 0.5f * grip.rim_radius &&
                    std::abs(glm::dot(off, block.through)) < block.half.z + 0.5f * grip.rim_radius;
                CHECK(!inside);
            }
            // Against the palm's front, inside its length, where the fingers curl round.
            const glm::vec3 from_palm = held_at - blocks[0].centre;
            CHECK(std::abs(glm::dot(from_palm, blocks[0].through) - blocks[0].half.z - grip.rim_radius) < 0.002f);
            CHECK(glm::dot(from_palm, blocks[0].along) > 0.0f);
            CHECK(glm::dot(from_palm, blocks[0].along) < blocks[0].half.y);
            CHECK(glm::dot(blocks[3].centre - blocks[0].centre, blocks[0].through) > 0.0f);
            CHECK(near(held[i].wrist, hand.wrist, 0.0001f));
        }
    }

    game = started_hole();
    enter_addressing(game);
    data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
    REQUIRE(data.my_figure);
    REQUIRE(data.my_figure->swing);
    CHECK(!data.my_figure->hands[0]);
    CHECK(!data.my_figure->hands[1]);
}
