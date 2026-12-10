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

TEST_CASE("looking into my bag: S and W choose along it, F adds while my hands have room, then replaces the marked club") {
    game_state state = looking_into_bag();
    const auto reopen = [&]() {
        finish_handling(state);
        update_game(state, interact_input(), 0.016f);
        REQUIRE(state.bag_view.has_value());
    };
    const std::size_t first = state.bag_view->highlighted;
    update_game(state, steps(-1, 0), 0.016f);
    CHECK(state.bag_view->highlighted == first + 1);
    CHECK(state.bag_view->lift_seconds < 0.02f);
    update_game(state, interact_input(), 0.016f);
    CHECK(state.carried_clubs.size() == 2U);
    CHECK(club_in_hand(state)->id == state.clubs[first + 1].id);
    CHECK(!state.bag_view.has_value());  // taking one closes it
    reopen();
    update_game(state, steps(-2, 0), 0.016f);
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

TEST_CASE("in my bag Q remains the watch and E selects carried clubs without moving the swap mark") {
    game_state state = looking_into_bag();
    apply_carried_clubs(state, club_inventory{{state.clubs[0].id, state.clubs[1].id}, 0});
    const std::size_t mark = state.bag_view->replacement;
    input_state keys;
    keys.key_q.is_down = true;
    keys.key_e.pressed = true;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    REQUIRE(state.bag_view);
    CHECK(state.watch.held);
    CHECK(club_in_hand(state)->id == state.clubs[1].id);
    CHECK(state.bag_view->replacement == mark);
    CHECK(!state.handling);
    state.local_unix_ms += 1000;
    keys.key_e.pressed = false;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    const render_data reading = frame_of(state);
    REQUIRE(reading.my_figure->watch);
    const glm::mat4 vp = glm::perspective(glm::radians(60.0f), 4.0f / 3.0f, 0.03f, 100.0f) *
        glm::lookAt(reading.camera_position, reading.camera_target, world_up);
    const auto watch = project_to_screen(vp, glm::vec3(reading.my_figure->watch->frame[3]));
    REQUIRE(watch);
    CHECK(std::abs(watch->x) < 0.9f);
    CHECK(std::abs(watch->y) < 0.9f);
    keys = {};
    keys.wheel_steps = -1;
    const std::size_t head = state.bag_view->highlighted;
    update_game(state, game_input_from_keys(keys, 0.0f, state.tuning.setup, true), 0.02f);
    REQUIRE(state.bag_view);
    CHECK(state.bag_view->highlighted == head + 1);
    CHECK(club_in_hand(state)->id == state.clubs[1].id);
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
    // Every club in the bag has its head there; carried ones do not.
    CHECK(data.bag_heads.size() == state.clubs.size() - state.carried_clubs.size());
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

