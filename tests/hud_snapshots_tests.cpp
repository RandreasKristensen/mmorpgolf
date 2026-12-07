#include "doctest.h"
#include "test_support.h"

#include "game/remote_players.h"
#include "game/bag_handling.h"

TEST_CASE("late bag and item snapshots resume part way, silently, without restarting on another row") {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.status = net_status::connected;
    state.online.account_id = 1;
    state.online.server_now = 1000000000;
    room_player player;
    player.motion = net_motion{};
    state.online.players[2] = player;
    bag_handling handling;
    handling.kind = handling_kind::club;
    handling.club_out = state.clubs[0].id;
    handling.club_in = state.clubs[1].id;
    const std::int64_t start = state.online.server_now - 200000;
    state.online.bags[2] = room_bag{bag_place{}, state.clubs[1].id, {state.clubs[1].id}, handling, start};
    state.online.item_uses[1] = room_item_use{2, state.default_loadout.smokable, start};
    state.audio_events.clear();
    update_remote_players(state, 0.0f);
    const remote_avatar& avatar = state.remote_avatars.at(2);
    REQUIRE(avatar.handling);
    REQUIRE(avatar.smoking);
    CHECK(near(avatar.handling->elapsed, 0.2f, 0.001f));
    CHECK(near(avatar.smoking->elapsed, 0.2f, 0.001f));
    CHECK(state.audio_events.empty());
    state.online.server_now += 100000;
    update_remote_players(state, 0.1f);
    REQUIRE(avatar.handling);
    CHECK(near(avatar.handling->elapsed, 0.3f, 0.001f));
    // A held-id change without a handling start never invents a bag swap.
    state.online.bags[2].club_in_hand = state.clubs[2].id;
    state.online.bags[2].carried_clubs = {state.clubs[1].id, state.clubs[2].id};
    update_remote_players(state, 0.0f);
    REQUIRE(avatar.handling);
    CHECK(near(avatar.handling->elapsed, 0.3f, 0.001f));
    state.remote_avatars.clear();
    state.online.server_now += 10000000;
    update_remote_players(state, 0.0f);
    CHECK(!state.remote_avatars.at(2).handling);
    CHECK(!state.remote_avatars.at(2).smoking);
    CHECK(state.audio_events.empty());
}
