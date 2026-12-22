#include "doctest.h"

#include "core/render_frame.h"
#include "core/key_bindings.h"
#include "core/render_gear.h"
#include "game/bag_view.h"
#include "game/carried_clubs.h"
#include "game/golf_bag.h"
#include "game/interactables.h"
#include "game/text_assets.h"
#include "renderer/hud_overlay.h"
#include "physics/vector_math.h"
#include "test_support.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// Beside my bag on my cart, room for three clubs, looking into it.
game_state looking_into_bag() {
    game_state state = started_hole();
    state.tuning.player.club_carry.second_total_level = 0;
    state.tuning.player.club_carry.third_total_level = 0;
    state.player.position = bag_position(state) - yaw_direction(state.cart.pose.yaw) * 1.0f;
    state.player.position.y = terrain_height(state.area, state.player.position);
    CHECK(nearest_interactable(state)->kind == interactable_kind::bag);
    update_game(state, interact_input(), 0.016f);
    CHECK(state.bag_view.has_value());
    return state;
}

game_input steps(const int bag, const int replacement) {
    game_input input;
    input.bag_steps = bag;
    input.replacement_steps = replacement;
    return input;
}

render_data frame_of(const game_state& state) {
    static const text_assets text = *load_text_assets(asset_root());
    return make_render_data(state, text, shipped_content().skills, render_meshes{}, test_props(), 60.0f, true);
}
}

TEST_CASE("looking into my bag: S and W choose along it, F swaps by default and adds only with a free slot marked") {
    game_state state = looking_into_bag();
    const auto reopen = [&]() {
        finish_handling(state);
        REQUIRE(state.bag_view.has_value());
    };
    const std::size_t first = state.bag_view->highlighted;
    update_game(state, steps(-1, 1), 0.016f);
    CHECK(state.bag_view->replacement == 1U);
    CHECK(frame_of(state).carried_clubs[1].marked);
    CHECK(state.bag_view->highlighted == first + 1);
    CHECK(state.bag_view->lift_seconds < 0.02f);
    update_game(state, interact_input(), 0.016f);
    CHECK(state.carried_clubs.size() == 2U);
    CHECK(club_in_hand(state)->id == state.clubs[first + 1].id);
    CHECK(state.bag_view.has_value());  // setup stays open through handling
    reopen();
    update_game(state, steps(-2, 1), 0.016f);
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.carried_clubs.size() == 3U);
    // Full hands: the replacement control moves the mark.
    reopen();
    update_game(state, steps(-3, -1), 0.016f);
    const std::size_t marked = state.bag_view->replacement;
    const std::string outgoing = state.carried_clubs[marked];
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.handling.has_value());
    CHECK(state.handling->club_out == outgoing);
    CHECK(state.carried_clubs.size() == 3U);
    CHECK(std::find(state.carried_clubs.begin(), state.carried_clubs.end(), outgoing) == state.carried_clubs.end());
    // A carried club taken again goes back in the bag.
    reopen();
    const std::string held = club_in_hand(state)->id;
    const std::size_t held_index = state.selected_club;
    game_input pointed;
    pointed.bag_pointed = held_index;
    update_game(state, pointed, 0.016f);
    update_game(state, interact_input(), 0.016f);
    CHECK(std::find(state.carried_clubs.begin(), state.carried_clubs.end(), held) == state.carried_clubs.end());
    CHECK(club_in_my_bag(state, held_index));
    // Esc closes it.
    reopen();
    game_input escape;
    escape.cancel = true;
    update_game(state, escape, 0.016f);
    CHECK(!state.bag_view.has_value());
}

TEST_CASE("opening my bag defaults to swapping even after unlocking extra clubs") {
    game_state state = looking_into_bag();
    const std::string outgoing = club_in_hand(state)->id;
    CHECK(state.bag_view->replacement == 0U);
    CHECK(frame_of(state).carried_clubs[0].marked);
    update_game(state, steps(-1, 0), 0.016f);
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.carried_clubs.size() == 1U);
    REQUIRE(state.handling);
    CHECK(state.handling->club_out == outgoing);
    finish_handling(state);
    open_bag_view(state);
    CHECK(state.bag_view->replacement == 0U);
}

TEST_CASE("in my bag Q and E move the swap mark back and on, as they page everywhere, leaving the watch and the club in hand") {
    game_state state = looking_into_bag();
    apply_carried_clubs(state, club_inventory{{state.clubs[0].id, state.clubs[1].id}, 0});
    const std::size_t mark = state.bag_view->replacement;
    const std::string in_hand = club_in_hand(state)->id;
    input_state keys;
    keys.key_e.pressed = true;
    keys.key_e.is_down = true;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    REQUIRE(state.bag_view);
    CHECK(state.bag_view->replacement != mark);
    keys = {};
    keys.key_q.pressed = true;
    keys.key_q.is_down = true;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    REQUIRE(state.bag_view);
    CHECK(state.bag_view->replacement == mark);
    CHECK(!state.watch.held);
    CHECK(club_in_hand(state)->id == in_hand);
    CHECK(!state.handling);
    // Out of my bag Q is the watch and E the next carried club.
    CHECK(game_input_from_keys(keys, 0.0f, state.tuning.setup, false).watch_held);
    input_state next;
    next.key_e.pressed = true;
    CHECK(game_input_from_keys(next, 0.0f, state.tuning.setup, false).carried_steps == 1);
    // The wheel moves the bag's highlight, never the club in hand or the mark.
    keys = {};
    keys.wheel_steps = -1;
    const std::size_t head = state.bag_view->highlighted;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    REQUIRE(state.bag_view);
    CHECK(state.bag_view->highlighted == head + 1);
    CHECK(club_in_hand(state)->id == in_hand);
    CHECK(state.bag_view->replacement == mark);
}

TEST_CASE("looking into my bag permits the watch while movement waits") {
    game_state state = looking_into_bag();
    const glm::vec3 standing = state.player.position;
    game_input q;
    q.watch_held = true;
    q.forward_held = true;
    for (int i = 0; i < 30; ++i) { update_game(state, q, 0.02f); }
    CHECK(state.watch.held);
    CHECK(horizontal_distance(state.player.position, standing) < 0.001f);
}

TEST_CASE("a club laid down elsewhere is not in my bag and cannot be chosen") {
    game_state state = looking_into_bag();
    const std::size_t next = state.bag_view->highlighted + 1;
    state.save.clubs.left.push_back(left_club{state.clubs[next].id, "elsewhere", glm::vec3(0.0f), 0.0f});
    CHECK(!club_in_my_bag(state, next));
    update_game(state, steps(-1, 0), 0.016f);
    CHECK(state.bag_view->highlighted == next + 1);
    game_input pointed;
    pointed.bag_pointed = next;
    update_game(state, pointed, 0.016f);
    CHECK(state.bag_view->highlighted == next + 1);
}

TEST_CASE("the view eases down into my bag and the highlighted club is lifted") {
    game_state state = looking_into_bag();
    update_game(state, steps(-2, 0), 0.016f);
    for (int i = 0; i < 40; ++i) { update_game(state, game_input{}, 0.02f); }
    CHECK(bag_view_ease(state) == 1.0f);
    const std::size_t highlighted = state.bag_view->highlighted;
    CHECK(bag_club_lift(state, highlighted) == 1.0f);
    CHECK(bag_club_lift(state, highlighted + 1) == 0.0f);

    const render_data data = frame_of(state);
    REQUIRE(!data.bag_heads.empty());
    // Carried clubs leave selectable openings; laid-down clubs are excluded.
    CHECK(data.bag_heads.size() == state.clubs.size());
    for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
        const glm::mat4 view_proj = glm::perspective(glm::radians(data.camera_fov_degrees), aspect, 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
        for (const auto& [slot, head] : data.bag_heads) {
            (void)slot;
            const glm::vec4 clip = view_proj * glm::vec4(head, 1.0f);
            REQUIRE(clip.w > 0.0f);
            const glm::vec2 seen = glm::vec2(clip) / clip.w;
            // Looking down into it: every head is in the picture, near its middle.
            CHECK(std::abs(seen.x) < 0.8f);
            CHECK(std::abs(seen.y) < 0.8f);
        }
    }
    // The highlighted club is drawn lifted; the heads the cursor picks from stay at rest.
    const std::vector<render_bag_club> drawn = bag_clubs_of(state, 0);
    const auto lifted = std::find_if(drawn.begin(), drawn.end(), [&](const render_bag_club& club) { return club.slot == highlighted; });
    REQUIRE(lifted != drawn.end());
    CHECK(std::abs(lifted->lift - state.tuning.player.bag_view.lift) < 1e-5f);
    game_state moved = state;
    update_game(moved, steps(-1, 0), 0.016f);
    for (int i = 0; i < 10; ++i) { update_game(moved, game_input{}, 0.02f); }
    REQUIRE(moved.bag_view->highlighted != highlighted);
    CHECK(frame_of(moved).bag_heads == data.bag_heads);
}

TEST_CASE("the cursor picks a club by its head's zone: every head its own, a held one kept across a border, none off the bag") {
    game_state state = looking_into_bag();
    for (int i = 0; i < 40; ++i) { update_game(state, game_input{}, 0.02f); }
    const render_data data = frame_of(state);
    REQUIRE(data.bag_heads.size() >= 2U);
    for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
        const glm::mat4 view_proj = glm::perspective(glm::radians(data.camera_fov_degrees), aspect, 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
        const auto seen = [&](const glm::vec3& head) {
            const glm::vec4 clip = view_proj * glm::vec4(head, 1.0f);
            return glm::vec2(clip) / clip.w;
        };
        for (const auto& [slot, head] : data.bag_heads) {
            CHECK(bag_club_at(view_proj, data.bag_heads, seen(head), aspect, std::nullopt) == std::optional<std::size_t>(slot));
        }
        // Just past the border between two heads the held club keeps it; well past, the other takes it.
        const auto& [a, a_head] = data.bag_heads[0];
        const auto& [b, b_head] = data.bag_heads[1];
        const glm::vec2 from = seen(a_head);
        const glm::vec2 to = seen(b_head);
        const auto chooses = [&](const float share, const std::optional<std::size_t> held) {
            std::vector<std::pair<std::size_t, glm::vec3>> two{data.bag_heads[0], data.bag_heads[1]};
            return bag_club_at(view_proj, two, glm::mix(from, to, share), aspect, held);
        };
        CHECK(chooses(0.53f, std::nullopt) == std::optional<std::size_t>(b));
        CHECK(chooses(0.53f, a) == std::optional<std::size_t>(a));
        CHECK(chooses(0.9f, a) == std::optional<std::size_t>(b));
        CHECK(!bag_club_at(view_proj, data.bag_heads, glm::vec2(0.99f, -0.99f), aspect, std::nullopt).has_value());
    }
}


TEST_CASE("the map marks my left clubs here with their existing icons and removes picked-up clubs") {
    game_state state = looking_into_bag();
    state.course_map_active = true;
    const glm::vec3 position = state.player.position + glm::vec3(12.0f, 0.0f, -23.0f);
    state.save.clubs.left.push_back({state.clubs[1].id, state.place.id, position, 0.0f});
    state.save.clubs.left.push_back({state.clubs[2].id, "elsewhere", position, 0.0f});
    const render_data data = frame_of(state);
    REQUIRE(data.map_left_clubs.size() == 1U);
    CHECK(data.map_left_clubs[0].position == position);
    const pixel_icon* icon = find_pixel_icon(state.icons, state.clubs[1].club_class);
    REQUIRE(icon);
    CHECK(data.map_left_clubs[0].icon.rows == icon->rows);
    state.save.clubs.left.clear();
    CHECK(frame_of(state).map_left_clubs.empty());
}

TEST_CASE("bag carry rows accept mouse selection including free slots but exclude down and locked clubs") {
    game_state state = looking_into_bag();
    const render_data data = frame_of(state);
    for (const overlay_grid grid : {overlay_grid{554, 416}, overlay_grid{640, 360}, overlay_grid{733, 314}}) {
        for (std::size_t row = 0; row < data.carried_clubs.size(); ++row) {
            const ui_rect box = carried_club_row_box(grid, data.carried_clubs.size(), row);
            CHECK(carried_club_slot_at(grid, data.carried_clubs, box.center) == data.carried_clubs[row].slot);
            CHECK(carried_club_slot_at(grid, data.carried_clubs, glm::vec2(rect_left(box) + 0.001f, box.center.y)) ==
                data.carried_clubs[row].slot);
        }
        CHECK(!carried_club_slot_at(grid, data.carried_clubs, glm::vec2(-0.9f)));
    }
    game_state restricted = state;
    restricted.tuning.player.club_carry.third_total_level = 100000;
    restricted.save.clubs.left.push_back({restricted.clubs[2].id, "elsewhere", glm::vec3(0.0f), 0.0f});
    const render_data rows = frame_of(restricted);
    REQUIRE(rows.carried_clubs.size() >= 4U);
    const overlay_grid grid{640, 360};
    // Down and locked rows have no carry-slot action, even between actionable rows.
    CHECK(!carried_club_slot_at(grid, rows.carried_clubs, carried_club_row_box(grid, rows.carried_clubs.size(), 1).center));
    CHECK(!carried_club_slot_at(grid, rows.carried_clubs, carried_club_row_box(grid, rows.carried_clubs.size(), 3).center));
    game_input click;
    click.bag_slot_clicked = 2;
    update_game(state, click, 0.016f);
    REQUIRE(state.bag_view);
    CHECK(state.bag_view->replacement == 2U);
    CHECK(frame_of(state).carried_clubs[2].marked);
    CHECK(state.carried_clubs.size() == 1U);
    CHECK(!state.handling);
    update_game(state, steps(-1, 0), 0.016f);
    update_game(state, interact_input(), 0.016f);
    REQUIRE(state.carried_clubs.size() == 2U);
    finish_handling(state);
    open_bag_view(state);
    const std::string returned = state.carried_clubs[0];
    game_input put_back;
    put_back.bag_return_slot = 0;
    update_game(state, put_back, 0.016f);
    CHECK(state.bag_view.has_value());
    REQUIRE(state.carried_clubs.size() == 1U);
    CHECK(state.carried_clubs[0] != returned);
    REQUIRE(state.handling);
    CHECK(state.handling->club_out == returned);
    CHECK(state.handling->club_in.empty());
}

TEST_CASE("the selected bag head has its short label anchored above it in the picture") {
    game_state state = looking_into_bag();
    update_game(state, steps(-2, 0), 0.016f);
    for (int i = 0; i < 40; ++i) { update_game(state, game_input{}, 0.02f); }
    const render_data data = frame_of(state);
    REQUIRE(data.bag_highlight);
    CHECK(data.bag_highlight->second == state.clubs[state.bag_view->highlighted].label);
    for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
        const glm::mat4 vp = glm::perspective(glm::radians(data.camera_fov_degrees), aspect, 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, world_up);
        const auto point = project_to_screen(vp, data.bag_highlight->first);
        REQUIRE(point);
        CHECK(std::abs(point->x) < 0.8f);
        CHECK(std::abs(point->y) < 0.8f);
        render_data marker;
        marker.bag_highlight = data.bag_highlight;
        overlay_batch batch;
        batch.grid = {static_cast<int>(360.0f * aspect), 360};
        draw_hud(batch, shipped_text_assets(), marker, vp);
        REQUIRE(!batch.vertices.empty());
        // Only the label is drawn above the head; no selection box covers it.
        for (const auto& vertex : batch.vertices) {
            CHECK(vertex.position.y > point->y);
        }
    }
}

TEST_CASE("empty bag openings can be hovered and clicked to return a carried club") {
    for (const float aspect : {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f}) {
        auto state = looking_into_bag();
        for (int i = 0; i < 40; ++i) { update_game(state, {}, 0.02f); }
        const auto data = frame_of(state);
        const std::size_t carried = state.selected_club;
        const auto opening = std::find_if(data.bag_heads.begin(), data.bag_heads.end(),
            [carried](const auto& head) { return head.first == carried; });
        REQUIRE(opening != data.bag_heads.end());
        const auto vp = glm::perspective(glm::radians(data.camera_fov_degrees), aspect, 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, world_up);
        const auto point = project_to_screen(vp, opening->second);
        REQUIRE(point);
        game_input click;
        click.bag_pointed = bag_club_at(vp, data.bag_heads, *point, aspect, std::nullopt);
        REQUIRE(click.bag_pointed == carried);
        click.take_club = true;
        update_game(state, click, 0.016f);
        finish_handling(state);
        CHECK(club_in_my_bag(state, carried));
        CHECK(state.carried_clubs.empty());
    }
}
