#include "doctest.h"

#include "core/render_frame.h"
#include "game/text_assets.h"
#include "game/text_ids.h"
#include "renderer/effect_icons.h"
#include "game/prompts.h"
#include "game/interactables.h"

#include "test_support.h"

#include <string>
#include <algorithm>
#include <tuple>

namespace {
const text_assets& text() {
    static const text_assets loaded = *load_text_assets(asset_root());
    return loaded;
}

render_data frame_for(const game_state& state) {
    return make_render_data(state, text(), shipped_content().skills, render_meshes{}, test_props(), 60.0f, true);
}
}

TEST_CASE("the shelf stands OFFLINE first in offline play, then where my bag is, with no seconds") {
    game_state state = started_hole();
    for (const auto& [where, icon, name] :
         {std::tuple{bag_where::on_cart, "bag_cart", text_hud_status_bag_cart},
          std::tuple{bag_where::on_back, "bag_back", text_hud_status_bag_back},
          std::tuple{bag_where::on_ground, "bag_ground", text_hud_status_bag_ground}}) {
        state.bag.where = where;
        const render_data data = frame_for(state);
        REQUIRE(data.effect_squares.size() >= 2U);
        CHECK(data.effect_squares[0].icon == "offline");
        CHECK(data.effect_squares[0].name == lookup_text(text(), text_hud_status_offline));
        CHECK(!data.effect_squares[0].description.empty());
        CHECK(data.effect_squares[1].icon == icon);
        CHECK(data.effect_squares[1].name == lookup_text(text(), name));
        for (const render_effect_square& square : {data.effect_squares[0], data.effect_squares[1]}) {
            CHECK(square.seconds.empty());
            CHECK(square.changes.empty());
            CHECK(effect_icon_known(square.icon));
        }
    }
}

TEST_CASE("online there is no OFFLINE square, a lost connection is a status and a room handoff shows nothing") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.status = net_status::connecting;
    render_data data = frame_for(state);
    REQUIRE(!data.effect_squares.empty());
    CHECK(data.effect_squares[0].icon != "offline");
    CHECK(data.notice_label == lookup_text(text(), text_hud_reconnecting));
    CHECK(data.notice_severity == message_severity::error);

    // Connected, between rooms.
    state.online.status = net_status::connected;
    state.online.room.reset();
    CHECK(frame_for(state).notice_label.empty());
}

TEST_CASE("walking, the HUD shows no swing clock, preview, bag heads or question") {
    const render_data data = frame_for(started_hole());
    CHECK(!data.swing_dial);
    CHECK(data.osd_line.empty());
    CHECK(data.bag_heads.empty());
    CHECK(!data.carried_clubs.empty());
}

TEST_CASE("the course map's title is the course, and online the room I am in") {
    game_state state = started_hole();
    state.course_map_active = true;
    render_data data = frame_for(state);
    CHECK(data.show_course_map);
    CHECK(data.map_course_name == state.place.name);
    CHECK(data.map_room_label.empty());

    state.play = play_mode::online;
    state.online.status = net_status::connected;
    online_room room;
    room.room_id = 42;
    state.online.room = room;
    data = frame_for(state);
    CHECK(data.map_room_label == format_text(text(), text_course_map_room, {{"room", "42"}}));
}

TEST_CASE("world words remain at the consequence, rise and fade, then expire without a notice") {
    game_state state = started_hole();
    const glm::vec3 at(2.0f, 0.3f, -4.0f);
    push_world_word(state, text_hud_water_penalty, at);
    push_world_word(state, text_hud_water_penalty, at);
    REQUIRE(state.world_words.size() == 1U);
    const render_data first = frame_for(state);
    REQUIRE(first.world_words.size() == 1U);
    CHECK(first.world_words.front().label == "+1 WATER");
    CHECK(first.world_words.front().position == at);
    CHECK(first.notice_label.empty());

    update_world_words(state, state.tuning.shot_numbers.lifetime_seconds * 0.95f);
    const render_data last = frame_for(state);
    REQUIRE(last.world_words.size() == 1U);
    CHECK(last.world_words.front().position == at);
    CHECK(last.world_words.front().lift > first.world_words.front().lift);
    CHECK(last.world_words.front().alpha < first.world_words.front().alpha);
    update_world_words(state, state.tuning.shot_numbers.lifetime_seconds);
    CHECK(frame_for(state).world_words.empty());
}

TEST_CASE("a mistimed strike shows EARLY or LATE once at the struck ball") {
    for (const float timing : {-0.5f, 0.5f}) {
        game_state state = started_hole();
        enter_addressing(state);
        state.address.setup.strike_timing = timing;
        state.address.swing_elapsed = swing_tempo_for(state.clubs[state.selected_club], state.tuning.swing).back_seconds;
        const glm::vec3 struck = state.ball->position;
        swing_through(state);
        REQUIRE(state.world_words.size() == 1U);
        CHECK(state.world_words.front().position == struck);
        CHECK(state.world_words.front().text_key == (timing < 0.0f ? text_hud_early : text_hud_late));
        CHECK(!state.notice);
    }
}

TEST_CASE("with a bag on my back the address prompt is absent but holding F still lifts a practice ball") {
    game_state state = started_hole();
    state.bag.where = bag_where::on_back;
    state.ball->kind = ball_kind::practice;
    state.player.position = state.ball->position;
    const auto prompts = prompts_here(state);
    CHECK(std::none_of(prompts.begin(), prompts.end(), [](const prompt_line& line) {
        return std::string(line.action) == text_prompt_address;
    }));
    CHECK(std::any_of(prompts.begin(), prompts.end(), [](const prompt_line& line) {
        return line.key == prompt_key::hold_f;
    }));
}
