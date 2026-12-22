#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "core/render_gear.h"
#include "game/golf_cart.h"
#include "game/seat_look.h"
#include "game/watch_action.h"
#include "physics/vector_math.h"
#include "renderer/cart_batch.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/watch_pose.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// At 60 frames a second, the most a hand may turn (degrees) or its wrist move
// (world units) from one frame to the next: calm, never a snap or a spin.
constexpr float calm_turn_degrees = 12.0f;
constexpr float calm_move = 0.1f;
constexpr float frame_seconds = 1.0f / 60.0f;

float degrees_between(const glm::vec3& a, const glm::vec3& b) {
    return glm::degrees(std::acos(std::clamp(glm::dot(glm::normalize(a), glm::normalize(b)), -1.0f, 1.0f)));
}

struct seated_moment {
    int side = 0;
    float progress = 0.0f;
    float steer = 0.0f;
    float off = 0.0f;
    cart_seat seat = cart_seat::driver;
};

render_data seated_frame(const seated_moment& moment) {
    game_state game = started_hole();
    game.ride = cart_ride{};
    game.ride->seat = moment.seat;
    game.ride->look = seat_look{moment.side, moment.progress};
    game.ride->hand_off_wheel = moment.off;
    game.cart.steer = moment.steer;
    game.player.position = seat_position(game.cart.pose, moment.seat, game.tuning.cart);
    game.player.yaw = game.cart.pose.yaw;
    game.look.head_yaw = glm::radians(175.0f) * static_cast<float>(moment.side);
    return make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
}

void check_calm(const std::vector<dap_hand_pose>& hands) {
    for (std::size_t k = 1; k < hands.size(); ++k) {
        CHECK(degrees_between(hands[k - 1].fingers, hands[k].fingers) < calm_turn_degrees);
        CHECK(degrees_between(hands[k - 1].facing, hands[k].facing) < calm_turn_degrees);
        CHECK(glm::length(hands[k - 1].wrist - hands[k].wrist) < calm_move);
    }
}

// Both hands through `moments`, one frame each.
void check_calm(const std::vector<seated_moment>& moments) {
    std::array<std::vector<dap_hand_pose>, 2> hands;
    for (const seated_moment& moment : moments) {
        const render_data data = seated_frame(moment);
        REQUIRE(data.my_figure);
        for (std::size_t i = 0; i < 2; ++i) {
            REQUIRE(data.my_figure->hands[i]);
            hands[i].push_back(*data.my_figure->hands[i]);
        }
    }
    check_calm(hands[0]);
    check_calm(hands[1]);
}

// Turning round to look back over `side`'s shoulder at the shipped pace.
std::vector<seated_moment> looking_back(const int side, const cart_seat seat) {
    const seat_look_tuning& tuning = started_hole().tuning.cart.look_back;
    std::vector<seated_moment> moments;
    for (float progress = 0.0f; progress < 1.0f;
         progress += 0.5f * frame_seconds / (progress < 0.5f ? tuning.turn_seconds : tuning.plant_seconds)) {
        moments.push_back({side, progress, 0.0f, 0.0f, seat});
    }
    moments.push_back({side, 1.0f, 0.0f, 0.0f, seat});
    return moments;
}
}

TEST_CASE("hand motion: turning round to look back and swapping shoulders never snaps or spins a hand") {
    for (const cart_seat seat : {cart_seat::driver, cart_seat::passenger}) {
        for (const int side : {1, -1}) {
            check_calm(looking_back(side, seat));
        }
    }
    // Back off one shoulder, then onto the other.
    std::vector<seated_moment> swap = looking_back(1, cart_seat::driver);
    std::reverse(swap.begin(), swap.end());
    const std::vector<seated_moment> other = looking_back(-1, cart_seat::driver);
    swap.insert(swap.end(), other.begin(), other.end());
    check_calm(swap);
}

TEST_CASE("hand motion: steering lock to lock and letting go of the wheel move the hands calmly") {
    std::vector<seated_moment> steering;
    for (int k = 0; k <= 60; ++k) { steering.push_back({0, 0.0f, -1.0f + static_cast<float>(k) / 30.0f}); }
    check_calm(steering);
    const float off_seconds = started_hole().tuning.cart.hand_off_wheel_seconds;
    std::vector<seated_moment> letting_go;
    for (float off = 0.0f; off < 1.0f; off += frame_seconds / off_seconds) { letting_go.push_back({0, 0.0f, 0.0f, off}); }
    letting_go.push_back({0, 0.0f, 0.0f, 1.0f});
    check_calm(letting_go);
}

// A watch hand an arm could hold: its forearm its length (within
// forearm_stretch, blending two elbows), its upper arm
// stretched no further than the reading pose itself stretches it
// (upper_arm_stretch, of its length; the pose holds the forearm across the
// line of sight where the tuning reads the watch), and its wrist bent no more
// than wrist_bend_degrees off the forearm's line, never folded back.
constexpr float upper_arm_stretch = 1.45f;
constexpr float forearm_stretch = 1.1f;
constexpr float wrist_bend_degrees = 75.0f;
float half_arm_of(const float eye_height) {
    return 0.5f * glm::length(figure_hanging_hand - figure_shoulder) * eye_height * figure_height_scale;
}
void check_reachable(const dap_hand_pose& hand, const float eye_height) {
    const float half_arm = half_arm_of(eye_height);
    CHECK(glm::length(hand.elbow - hand.shoulder) < upper_arm_stretch * half_arm);
    CHECK(glm::length(hand.wrist - hand.elbow) < forearm_stretch * half_arm);
    CHECK(degrees_between(hand.fingers, hand.wrist - hand.elbow) < wrist_bend_degrees);
}

TEST_CASE("hand motion: raising the watch turns the hand from how it rested as an arm can, standing and at the wheel turned either way") {
    struct start { bool seated; float steer; };
    for (const start from : {start{false, 0.0f}, start{true, 0.0f}, start{true, 1.0f}, start{true, -1.0f}}) {
        game_state game = started_hole();
        if (from.seated) {
            game.ride = cart_ride{};
            game.player.position = seat_position(game.cart.pose, cart_seat::driver, game.tuning.cart);
            game.player.yaw = game.cart.pose.yaw;
            game.cart.steer = from.steer;
        }
        const render_data data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
        REQUIRE(data.my_figure);
        REQUIRE(data.my_figure->hands[0]);
        const float eye_height = data.avatar_eye_height * data.my_figure->scale;
        // From the hand at rest, then the watch's hand as it comes up.
        std::vector<dap_hand_pose> hands{*data.my_figure->hands[0]};
        const float step = frame_seconds / game.tuning.player.watch.raise_seconds;
        for (float raised = step; raised < 1.0f + 0.5f * step; raised += step) {
            render_remote_avatar figure = *data.my_figure;
            figure.watch = watch_pose_for(figure, my_watch_eye(game), std::min(raised, 1.0f), game.tuning);
            hands.push_back(figure.watch->hand);
            check_reachable(figure.watch->hand, eye_height);
        }
        check_calm(hands);
    }
}

TEST_CASE("hand motion: turning round to look back with the watch up never stretches the arm, the watch coming round with the body") {
    game_state game = started_hole();
    game.ride = cart_ride{};
    game.player.position = seat_position(game.cart.pose, cart_seat::driver, game.tuning.cart);
    game.player.yaw = game.cart.pose.yaw;
    game.watch = watch_state{true, 0, 1.0f};
    std::vector<dap_hand_pose> hands;
    for (int frame = 0; frame < 120; ++frame) {
        // The view swung round in three quarters of a second, the body following.
        const float head = glm::radians(175.0f) * std::min(1.0f, static_cast<float>(frame) / 45.0f);
        game.look.head_yaw = head;
        game.ride->look = step_seat_look(game.ride->look, head, frame_seconds, game.tuning.cart.look_back);
        const render_data data = make_render_data(game, shipped_text_assets(), shipped_content().skills, {}, test_props(), 60, true);
        REQUIRE(data.my_figure);
        REQUIRE(data.my_figure->watch);
        const dap_hand_pose& hand = data.my_figure->watch->hand;
        check_reachable(hand, data.avatar_eye_height * data.my_figure->scale);
        hands.push_back(hand);
    }
    check_calm(hands);
}

TEST_CASE("hand motion: on a tilted cart the hand on the seat back keeps its elbow below it, in front of the chest") {
    for (const int side : {1, -1}) {
        for (const glm::vec3 axis : {glm::vec3(0.0f, 0.0f, 1.0f), glm::vec3(1.0f, 0.0f, 0.0f)}) {
            for (const float degrees : {-12.0f, 12.0f}) {
                render_data data = seated_frame({side, 1.0f});
                REQUIRE(data.my_figure);
                REQUIRE(data.carts.size() == 1U);
                render_cart& cart = data.carts[0];
                const glm::mat4 frame = cart_frame(cart);
                const glm::mat4 tilt =
                    glm::rotate(glm::mat4(1.0f), glm::radians(degrees), glm::normalize(glm::vec3(frame * glm::vec4(axis, 0.0f))));
                cart.up = glm::vec3(tilt * glm::vec4(cart.up, 0.0f));
                cart.forward = glm::vec3(tilt * glm::vec4(glm::vec3(frame[2]), 0.0f));
                reach_seat_backs(data, test_props());
                const render_remote_avatar& me = *data.my_figure;
                const figure_arm arm =
                    figure_arms(me, data.avatar_eye_height * me.scale, data.ball_visual_radius_meters)[side == 1 ? 0U : 1U];
                CHECK(glm::dot(arm.elbow - arm.shoulder, yaw_direction(me.yaw + me.look_back.twist)) > 0.0f);
                CHECK(arm.elbow.y < arm.wrist.y);
            }
        }
    }
}
