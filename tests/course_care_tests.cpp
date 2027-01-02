#include "doctest.h"
#include "test_support.h"

#include "core/render_frame.h"
#include "core/render_held.h"
#include "core/render_turf.h"
#include "game/address_play.h"
#include "game/ball_lift.h"
#include "game/body_shape.h"
#include "game/course_care.h"
#include "game/flag_play.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "physics/vector_math.h"
#include "renderer/bag_batch.h"
#include "renderer/cart_batch.h"
#include "renderer/ground_mark_batch.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <tuple>

#include <glm/gtc/matrix_transform.hpp>

namespace {
render_data frame_for(const game_state& state) {
    static const text_assets text = *load_text_assets(asset_root());
    return make_render_data(state, text, shipped_content().skills, render_meshes{}, test_props(), 60.0f, true);
}

ground_mark mark_at(const glm::vec3& centre, const mark_kind kind, const terrain_material ground, const std::uint64_t id) {
    ground_mark mark;
    mark.id = id;
    mark.kind = kind;
    mark.ground = ground;
    mark.centre = centre;
    mark.length = 0.2f;
    mark.width = 0.08f;
    mark.made_at_ms = 1;
    mark.expires_at_ms = std::int64_t{1} << 60;
    return mark;
}

// F held for `seconds`, as update_walking plays it.
void hold_f_for(game_state& state, const float seconds) {
    if (!state.ball_holding) { state.ball_holding = ball_hold{}; }
    game_input held;
    held.interact_held = true;
    for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) {
        update_ball_hold(state, held, 1.0f / 60.0f);
        update_care_work(state, 1.0f / 60.0f);
    }
}

glm::vec3 ahead_of_me(const game_state& state, const float meters) {
    const glm::vec3 at = state.player.position + yaw_direction(state.player.yaw) * (meters / state.tuning.scale.meters_per_world_unit);
    return glm::vec3(at.x, terrain_height(state.area, at), at.z);
}

float my_side_of(const game_state& state, const glm::vec3& point) {
    return glm::dot(point - state.player.position, yaw_left(yaw_direction(state.player.yaw)));
}

bool drawn(const render_data& data, const ground_box_paint paint) {
    return std::any_of(data.turf_pieces.begin(), data.turf_pieces.end(), [&](const render_turf_piece& p) { return p.paint == paint; });
}
}

TEST_CASE("what I hold but clubs is in the hand my clubs are not in") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.mode = game_mode::walking;
        state.hand = hand;
        const float off = hand == handedness::right ? 1.0f : -1.0f;
        turf_piece piece;
        piece.id = 7;
        piece.length = 0.15f;
        piece.width = 0.07f;
        piece.whole = true;
        piece.carried = true;
        piece.from = piece.position = state.player.position;
        piece.expires_at_ms = std::int64_t{1} << 60;
        state.marks.pieces = {piece};
        for (const auto& [holding, paint] : {std::pair{care_hold::turf, ground_box_paint::turf},
                                             std::pair{care_hold::sand_bottle, ground_box_paint::sand_bottle},
                                             std::pair{care_hold::rake, ground_box_paint::rake}}) {
            state.care = care_hands{holding, 7};
            const render_data data = frame_for(state);
            const auto held = std::find_if(data.turf_pieces.begin(), data.turf_pieces.end(), [&, wanted = paint](const render_turf_piece& p) {
                return p.paint == wanted && horizontal_distance(p.position, state.player.position) < 1.3f;
            });
            REQUIRE(held != data.turf_pieces.end());
            CHECK(my_side_of(state, held->position) * off > 0.15f);
        }
        const std::optional<carried_flag> flag = carried_flag_at(state, my_flag_account(state), 2.1f);
        REQUIRE(flag);
        CHECK(my_side_of(state, flag->foot) * off > 0.15f);
        // Level across the hand, the flag ahead.
        CHECK(std::abs(flag->tip.y - flag->foot.y) < 0.5f);
        CHECK(glm::dot(flag->tip - flag->foot, yaw_direction(state.player.yaw)) > 1.5f);
    }
}

TEST_CASE("a cart's sand bottle stays in its holder as the cart tilts on a slope, and is gone while I hold it") {
    game_state state = started_hole();
    REQUIRE(own_cart(state));
    for (int i = 0; i < 12; ++i) {
        state.cart.pose.position = anchor_on_terrain(state.area, state.cart.pose.position + glm::vec3(3.0f, 0.0f, 5.0f));
        state.cart.pose.yaw += 0.5f;
        state.cart.motion.yaw = state.cart.pose.yaw;
        const render_data data = frame_for(state);
        const auto bottle = std::find_if(data.turf_pieces.begin(), data.turf_pieces.end(),
                                         [](const render_turf_piece& p) { return p.paint == ground_box_paint::sand_bottle; });
        REQUIRE(bottle != data.turf_pieces.end());
        const auto cart = std::find_if(data.carts.begin(), data.carts.end(), [](const render_cart& c) { return c.owner == 0; });
        REQUIRE(cart != data.carts.end());
        const glm::vec3 local = glm::vec3(glm::inverse(cart_frame(*cart)) * glm::vec4(bottle->position, 1.0f));
        CHECK(near(local, state.tuning.cart.sand_bottle_at, 0.001f));
        CHECK(near(bottle->tilt * world_up, glm::normalize(glm::vec3(cart_frame(*cart)[1])), 0.001f));
    }
    state.care = care_hands{care_hold::sand_bottle, 0};
    state.player.position += glm::vec3(20.0f, 0.0f, 0.0f);
    const render_data taken = frame_for(state);
    CHECK(std::count_if(taken.turf_pieces.begin(), taken.turf_pieces.end(),
                        [](const render_turf_piece& p) { return p.paint == ground_box_paint::sand_bottle; }) == 1);
}

TEST_CASE("a divot flies up from its hole, tumbles, bounces and ends grass up where it lies, in its own grass's colour") {
    const glm::vec3 from(1.0f, 0.2f, 2.0f);
    const glm::vec3 to(1.0f, 0.1f, 6.0f);
    const thrown_turf start = thrown_turf_at(from, to, 0.12f, 0.87f, 0.0f, 1.0f);
    CHECK(near(start.at, from, 0.0001f));
    float highest = 0.0f;
    float last_z = from.z;
    float landed_at = 0.0f;
    glm::vec3 last = from;
    for (float t = 0.0f; t < 3.0f; t += 0.01f) {
        const thrown_turf now = thrown_turf_at(from, to, 0.12f, 0.87f, t, 1.0f);
        CHECK(now.at.z >= last_z - 0.0001f);
        CHECK(now.at.y >= 0.0999f);
        CHECK(glm::length(now.at - last) < 0.12f);  // never jumps
        last = now.at;
        last_z = now.at.z;
        highest = std::max(highest, now.at.y);
        if (now.landed && landed_at == 0.0f) { landed_at = t; }
    }
    CHECK(highest > 0.6f);
    CHECK(landed_at > 0.5f);
    CHECK(landed_at < 2.0f);
    CHECK(near(last, to, 0.0001f));
    CHECK(near(thrown_turf_at(from, to, 0.12f, 0.87f, 3.0f, 1.0f).tumble * world_up, world_up, 0.0001f));

    game_state state = started_hole();
    state.mode = game_mode::walking;
    turf_piece piece;
    piece.id = 3;
    piece.length = 0.15f;
    piece.width = 0.07f;
    piece.whole = true;
    piece.from = state.area.cups.front().centre;
    piece.position = state.player.position;
    piece.expires_at_ms = std::int64_t{1} << 60;
    state.marks.pieces = {piece};
    const render_data data = frame_for(state);
    const auto turf = std::find_if(data.turf_pieces.begin(), data.turf_pieces.end(),
                                   [](const render_turf_piece& p) { return p.paint == ground_box_paint::turf; });
    REQUIRE(turf != data.turf_pieces.end());
    CHECK(turf->grass == terrain_material::green);
}

TEST_CASE("F held kneels to a divot hole, puts it right in its own time and pays fitness, my own fresh one too") {
    for (const bool sand : {false, true}) {
        game_state state = started_hole();
        state.mode = game_mode::walking;
        state.ball.reset();
        state.look.pitch = -0.2f;
        turf_piece piece;
        piece.id = 7;
        piece.length = 0.15f;
        piece.width = 0.07f;
        piece.whole = piece.carried = true;
        piece.from = piece.position = state.player.position;
        piece.expires_at_ms = std::int64_t{1} << 60;
        state.marks.pieces = {piece};
        const glm::vec3 hole = ahead_of_me(state, 1.0f);
        state.marks.marks = {mark_at(hole, mark_kind::divot_hole, terrain_material::fairway, 9)};
        state.last_stroke_ms = 0;  // made since my last stroke
        state.care = care_hands{sand ? care_hold::sand_bottle : care_hold::turf, 7};
        const std::int64_t before = skill_xp(state.save.skills, "fitness");
        const render_data standing = frame_for(state);

        const float hold = state.tuning.player.ball_pickup_hold_seconds;
        hold_f_for(state, hold + 0.5f * state.tuning.marks.fill_seconds);
        REQUIRE(state.care_work);
        CHECK(state.marks.marks.front().kind == mark_kind::divot_hole);
        const render_data kneeling = frame_for(state);
        REQUIRE(kneeling.my_figure);
        CHECK(kneeling.my_figure->crouch > 0.9f);
        CHECK(kneeling.my_figure->stoop > 0.9f);
        REQUIRE(kneeling.my_figure->off_hand);
        CHECK(horizontal_distance(*kneeling.my_figure->off_hand, hole) < 0.1f);
        CHECK(kneeling.camera_position.y < standing.camera_position.y - 0.5f);
        CHECK(drawn(kneeling, ground_box_paint::sand) == sand);
        // The hole is in the middle of my picture, the world the right way up.
        const glm::mat4 view = glm::lookAt(kneeling.camera_position, kneeling.camera_target, world_up);
        const glm::vec3 seen = glm::vec3(view * glm::vec4(hole, 1.0f));
        CHECK(-seen.z > 0.0f);
        CHECK(std::abs(seen.x) < -0.3f * seen.z);
        CHECK(std::abs(seen.y) < -0.4f * seen.z);
        CHECK(glm::normalize(kneeling.camera_target - kneeling.camera_position).y > -0.999f);

        hold_f_for(state, state.tuning.marks.fill_seconds);
        CHECK(!state.care_work);
        CHECK(std::none_of(state.marks.marks.begin(), state.marks.marks.end(),
                           [](const ground_mark& m) { return m.kind == mark_kind::divot_hole; }));
        CHECK(skill_xp(state.save.skills, "fitness") > before);
    }
}

TEST_CASE("walking off gives up what I was putting right") {
    game_state state = started_hole();
    state.mode = game_mode::walking;
    state.care = care_hands{care_hold::sand_bottle, 0};
    state.marks.marks = {mark_at(ahead_of_me(state, 0.6f), mark_kind::divot_hole, terrain_material::fairway, 9)};
    hold_f_for(state, state.tuning.player.ball_pickup_hold_seconds + 0.3f);
    REQUIRE(state.care_work);
    state.player.position += yaw_direction(state.player.yaw) * 0.8f;
    update_care_work(state, 0.016f);
    CHECK(!state.care_work);
    CHECK(state.marks.marks.front().kind == mark_kind::divot_hole);
}

TEST_CASE("a pass of the rake smooths a large area round where I look, drawing it to and fro, and pays once") {
    game_state state = started_hole();
    state.mode = game_mode::walking;
    state.ball.reset();
    state.look.pitch = -0.8f;
    lying_rake rake;
    rake.id = 4;
    rake.position = ahead_of_me(state, 2.5f);
    state.marks.rakes = {rake};
    state.marks.marks.clear();
    for (std::uint64_t i = 0; i < 8; ++i) {
        const float angle = 0.8f * static_cast<float>(i);
        const glm::vec3 at = ahead_of_me(state, 1.2f) + yaw_direction(angle) * 2.4f;
        state.marks.marks.push_back(mark_at(at, mark_kind::footprint, terrain_material::bunker, 10 + i));
    }
    const glm::vec3 far = ahead_of_me(state, 9.0f);
    state.marks.marks.push_back(mark_at(far, mark_kind::footprint, terrain_material::bunker, 50));
    state.last_stroke_ms = 0;  // made since my last stroke: raking pays all the same
    // Taken from well off, and the same hold rakes.
    const float hold = state.tuning.player.ball_pickup_hold_seconds;
    hold_f_for(state, hold + state.tuning.marks.rake_take_seconds + 0.05f);
    CHECK(state.care.holding == care_hold::rake);
    const std::int64_t before = skill_xp(state.save.skills, "fitness");
    hold_f_for(state, 0.4f * state.tuning.marks.rake_seconds);
    REQUIRE(state.care_work);
    float nearest = 1.0e9f;
    float furthest = 0.0f;
    for (int i = 0; i < 20; ++i) {
        const render_data data = frame_for(state);
        for (const render_turf_piece& p : data.turf_pieces) {
            if (p.paint == ground_box_paint::rake && p.width > 0.3f) {
                const float off = horizontal_distance(p.position, state.player.position);
                nearest = std::min(nearest, off);
                furthest = std::max(furthest, off);
            }
        }
        hold_f_for(state, 0.02f);
    }
    CHECK(furthest - nearest > 0.4f);
    hold_f_for(state, state.tuning.marks.rake_seconds);
    REQUIRE(state.marks.marks.size() == 1U);
    CHECK(state.marks.marks.front().id == 50U);
    CHECK(skill_xp(state.save.skills, "fitness") - before == state.rewards.course_care.xp);
}

TEST_CASE("a carried club hangs at one angle for my height, its head clear of level ground, whatever hill I face or hop I make") {
    for (const int height : {min_height_cm, 175, max_height_cm}) {
        for (const char* id : {"driver", "seven_iron", "lob_wedge", "putter"}) {
            std::optional<float> lean;
            for (const float slope : {0.0f, 0.5f, 3.0f}) {
                for (const float hop : {0.0f, 0.6f}) {
                    game_state state = started_hole();
                    state.mode = game_mode::walking;
                    state.height_cm = height;
                    const glm::vec3 feet = state.player.position;
                    const glm::vec3 ahead = yaw_direction(state.player.yaw);
                    for (auto& vertex : state.area.ground.vertices) {
                        vertex.position.y = feet.y + std::max(0.0f, slope * glm::dot(vertex.position - feet, ahead));
                    }
                    state.player.position.y = terrain_height(state.area, feet) + hop;
                    const auto found = std::find_if(state.clubs.begin(), state.clubs.end(), [id](const club_definition& c) { return c.id == id; });
                    REQUIRE(found != state.clubs.end());
                    state.selected_club = static_cast<std::size_t>(found - state.clubs.begin());
                    const render_data data = frame_for(state);
                    REQUIRE(data.my_figure);
                    const render_remote_avatar& me = *data.my_figure;
                    REQUIRE(me.carried_club_model == found->model);
                    if (!lean) { lean = me.carried_club_lean; }
                    CHECK(near(me.carried_club_lean, *lean, 0.0001f));
                    const prop_model& model = test_props().at(found->model);
                    const glm::mat4 frame = carried_club_frame(me, data.avatar_eye_height * me.scale, model, me.carried_club_lean);
                    const club_fit fit = club_fit_of(model, found->spec.static_loft_degrees, data.club_head_scale);
                    float lowest = 1.0e9f;
                    for (const glm::vec3& corner : fit.head_corners) {
                        lowest = std::min(lowest, (frame * glm::vec4(corner + model.point("grip"), 1.0f)).y - me.position.y);
                    }
                    CHECK(lowest > 0.08f);
                }
            }
        }
    }
}

TEST_CASE("a rake comes up off the ground into my hand without a jump, and is carried level, its head ahead") {
    game_state state = started_hole();
    state.mode = game_mode::walking;
    state.ball.reset();
    lying_rake rake;
    rake.id = 4;
    rake.position = ahead_of_me(state, 1.0f);
    rake.yaw = state.player.yaw + 1.3f;
    state.marks.rakes = {rake};
    state.marks.marks.clear();
    const auto head_of = [&state]() -> glm::vec3 {
        std::vector<glm::vec3> heads;
        for (const render_turf_piece& p : frame_for(state).turf_pieces) {
            if (p.paint == ground_box_paint::rake && p.width > 0.3f) { heads.push_back(p.position); }
        }
        CHECK(heads.size() == 1U);
        return heads.empty() ? glm::vec3(0.0f) : heads.front();
    };
    glm::vec3 last = head_of();
    begin_care_here(state);
    REQUIRE(state.care_work);
    CHECK(state.care.holding == care_hold::none);
    for (int i = 0; i < 70; ++i) {
        const glm::vec3 now = head_of();
        CHECK(glm::length(now - last) < 0.12f);
        last = now;
        update_care_work(state, 1.0f / 60.0f);
    }
    CHECK(state.care.holding == care_hold::rake);
    const render_data data = frame_for(state);
    const auto handle = std::find_if(data.turf_pieces.begin(), data.turf_pieces.end(),
                                     [](const render_turf_piece& p) { return p.paint == ground_box_paint::rake && p.thickness > 1.0f; });
    REQUIRE(handle != data.turf_pieces.end());
    CHECK(std::abs((handle->tilt * world_up).y) < 0.25f);
    CHECK(glm::dot(handle->position - state.player.position, yaw_direction(state.player.yaw)) > 0.5f);
}

TEST_CASE("clubs, rake, flag and sand bottle lie against the palm inside the closed fingers, never through the hand") {
    const float unit = shipped_content().tuning.scale.meters_per_world_unit;
    // How far `hand`'s palm's middle is from the line through `at` along `way`, out of the palm's face.
    const auto check_held = [unit](const dap_hand_pose& hand, const glm::vec3& at, const glm::vec3& way, const float radius) {
        const glm::vec3 off = at - hand.palm;
        const glm::vec3 across = off - way * glm::dot(off, way);
        CHECK(near(glm::dot(across, hand.facing), 0.5f * hand.size.palm.z + radius / unit, 0.002f));
        // Square to the fingers, out by their roots where they curl.
        CHECK(std::abs(glm::dot(way, hand.fingers)) < 0.01f);
        CHECK(glm::dot(across, hand.fingers) > 0.0f);
        CHECK(glm::dot(across, hand.fingers) < 0.6f * hand.size.palm.y);
        CHECK(glm::dot(way, hand.thumb_side) > 0.99f);
        CHECK(hand.grip > 0.3f);
    };
    for (const handedness side : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.mode = game_mode::walking;
        state.hand = side;
        const std::size_t club_hand = side == handedness::right ? 1U : 0U;
        const std::size_t off_hand = 1U - club_hand;
        {
            const render_data data = frame_for(state);
            REQUIRE(data.my_figure);
            const render_remote_avatar& me = *data.my_figure;
            REQUIRE(me.hands[club_hand]);
            const prop_model& model = test_props().at(me.carried_club_model);
            const glm::mat4 frame = carried_club_frame(me, data.avatar_eye_height * me.scale, model, me.carried_club_lean);
            check_held(*me.hands[club_hand], glm::vec3(frame * glm::vec4(model.point("grip"), 1.0f)),
                       -safe_normalize(glm::vec3(frame[1]), world_up), 0.016f);
        }
        for (const auto& [holding, paint, radius] : {std::tuple{care_hold::rake, ground_box_paint::rake, 0.015f},
                                                     std::tuple{care_hold::sand_bottle, ground_box_paint::sand_bottle, 0.045f}}) {
            state.care = care_hands{holding, 0};
            const render_data data = frame_for(state);
            REQUIRE(data.my_figure->hands[off_hand]);
            const auto handle = std::find_if(data.turf_pieces.begin(), data.turf_pieces.end(), [wanted = paint](const render_turf_piece& p) {
                return p.paint == wanted && p.thickness > 0.2f;
            });
            REQUIRE(handle != data.turf_pieces.end());
            const glm::vec3 up = handle->tilt * world_up;
            check_held(*data.my_figure->hands[off_hand], handle->position, holding == care_hold::rake ? -up : up, radius);
        }
        state.care = care_hands{};
        flag_out flag;
        flag.hole = 0;
        flag.carrier = my_flag_account(state);
        state.flags_out = {flag};
        const render_data data = frame_for(state);
        REQUIRE(data.level_flags.size() == 1U);
        REQUIRE(data.my_figure->hands[off_hand]);
        const auto& [foot, tip] = data.level_flags.front();
        check_held(*data.my_figure->hands[off_hand], foot, safe_normalize(tip - foot, world_up), 0.01f);
    }
}

TEST_CASE("a divot's turf is the oval of the hole it came out of, grass up over soil") {
    render_turf_piece piece;
    piece.position = glm::vec3(2.0f, 1.0f, 3.0f);
    piece.yaw = 0.7f;
    piece.length = 0.4f;
    piece.width = 0.16f;
    piece.thickness = 0.06f;
    const std::vector<render_turf_piece> pieces{piece};
    world_marker_scene scene;
    scene.turf_pieces = &pieces;
    world_marker_batch batch;
    append_ground_marks(batch, scene, test_scene_colors());
    REQUIRE(!batch.vertices().empty());
    const glm::vec3 along = yaw_direction(piece.yaw);
    float longest = 0.0f;
    float widest = 0.0f;
    for (const world_marker_vertex& vertex : batch.vertices()) {
        const glm::vec3 off = vertex.position - piece.position;
        const float l = glm::dot(off, along) / (0.5f * piece.length);
        const float w = glm::dot(off, yaw_left(along)) / (0.5f * piece.width);
        // Every corner is on the oval's rim: none out at a box's.
        CHECK(near(l * l + w * w, 1.0f, 0.001f));
        longest = std::max(longest, std::abs(l));
        widest = std::max(widest, std::abs(w));
    }
    CHECK(near(longest, 1.0f, 0.001f));
    CHECK(near(widest, 1.0f, 0.001f));
}

TEST_CASE("turf I carry lies grass up on my open palm before me, and the hand turns over to pat it once it is laid") {
    for (const handedness side : {handedness::right, handedness::left}) {
        game_state state = started_hole();
        state.mode = game_mode::walking;
        state.ball.reset();
        state.hand = side;
        const std::size_t off_hand = side == handedness::right ? 0U : 1U;
        turf_piece piece;
        piece.id = 7;
        piece.length = 0.15f;
        piece.width = 0.07f;
        piece.whole = piece.carried = true;
        piece.from = piece.position = state.player.position;
        piece.expires_at_ms = std::int64_t{1} << 60;
        state.marks.pieces = {piece};
        state.marks.marks = {mark_at(ahead_of_me(state, 1.0f), mark_kind::divot_hole, terrain_material::fairway, 9)};
        state.care = care_hands{care_hold::turf, 7};
        const render_data carried = frame_for(state);
        REQUIRE(carried.my_figure);
        REQUIRE(carried.my_figure->hands[off_hand]);
        const dap_hand_pose& hand = *carried.my_figure->hands[off_hand];
        CHECK(hand.facing.y > 0.99f);
        CHECK(hand.grip < 0.5f);
        const auto turf = std::find_if(carried.turf_pieces.begin(), carried.turf_pieces.end(),
                                       [](const render_turf_piece& p) { return p.paint == ground_box_paint::turf; });
        REQUIRE(turf != carried.turf_pieces.end());
        // On the palm's face, not in the hand.
        CHECK(near(turf->position, hand.palm + hand.facing * (0.5f * hand.size.palm.z), 0.001f));
        CHECK(near(turf->tilt * world_up, world_up, 0.001f));
        CHECK(glm::dot(turf->position - state.player.position, yaw_direction(state.player.yaw)) > 0.2f);

        begin_care_here(state);
        REQUIRE(state.care_work);
        state.care_work->seconds = 0.6f * state.care_work->whole;
        const render_data patting = frame_for(state);
        REQUIRE(patting.my_figure->hands[off_hand]);
        CHECK(patting.my_figure->hands[off_hand]->facing.y < -0.9f);
    }
}

TEST_CASE("a bunker two holes share or drawn in pieces has one rake, out of its sand, and no two rakes lie side by side") {
    game_state state = started_hole();
    const marks_tuning& tuning = state.tuning.marks;
    const auto box = [](const glm::vec2& at, const glm::vec2& half) {
        return make_material_zone(material_zone_type::bunker, {at + glm::vec2(-half.x, -half.y), at + glm::vec2(half.x, -half.y),
                                                               at + glm::vec2(half.x, half.y), at + glm::vec2(-half.x, half.y)}, {});
    };
    play_area area;
    const auto rakes_by = [&](const std::vector<material_zone>& zones) {
        area.zones = zones;
        area.surface = surface_index{};
        return bunker_rakes(area, tuning);
    };
    CHECK(rakes_by({box({0.0f, 0.0f}, {4.0f, 3.0f})}).size() == 1U);
    // The same bunker twice, two overlapping pieces, and two almost touching.
    CHECK(rakes_by({box({0.0f, 0.0f}, {4.0f, 3.0f}), box({0.0f, 0.0f}, {4.0f, 3.0f})}).size() == 1U);
    CHECK(rakes_by({box({0.0f, 0.0f}, {4.0f, 3.0f}), box({5.0f, 1.0f}, {4.0f, 3.0f})}).size() == 1U);
    CHECK(rakes_by({box({0.0f, 0.0f}, {4.0f, 3.0f}), box({8.5f, 0.0f}, {4.0f, 3.0f})}).size() == 1U);
    // Two small ones side by side share; two far apart have their own.
    CHECK(rakes_by({box({0.0f, 0.0f}, {0.5f, 0.5f}), box({2.5f, 0.0f}, {0.5f, 0.5f})}).size() == 1U);
    CHECK(rakes_by({box({0.0f, 0.0f}, {4.0f, 3.0f}), box({40.0f, 0.0f}, {4.0f, 3.0f})}).size() == 2U);
}

TEST_CASE("no two rakes start side by side, and none in sand or water, on any shipped course") {
    std::vector<std::string> wrong;
    std::size_t lying = 0;
    for (const course_definition& course : shipped_content().courses) {
        game_state state = make_game_state(shipped_content(), save_data{});
        REQUIRE(test_start_course(state, course));
        const marks_tuning& tuning = state.tuning.marks;
        const std::vector<lying_rake> rakes = bunker_rakes(state.area, tuning);
        lying += rakes.size();
        for (std::size_t i = 0; i < rakes.size(); ++i) {
            const glm::vec3& at = rakes[i].position;
            const std::string where = course.id + " at " + std::to_string(at.x) + ", " + std::to_string(at.z);
            const terrain_material ground = sample_area(state.area, at).material;
            if (ground == terrain_material::bunker || ground == terrain_material::water) {
                wrong.push_back("in sand or water, " + where);
            }
            for (std::size_t j = 0; j < i; ++j) {
                if (horizontal_distance(at, rakes[j].position) < tuning.rake_spacing_meters) {
                    wrong.push_back("side by side, " + where);
                }
            }
        }
    }
    for (const std::string& rake : wrong) {
        std::cout << "  rake " << rake << '\n';
    }
    std::cout << "  rakes on shipped courses: " << lying << '\n';
    CHECK(lying > 0U);
    CHECK(wrong.empty());
}
