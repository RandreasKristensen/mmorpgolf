#include "doctest.h"
#include "test_support.h"

#include "game/radio_index.h"
#include "game/radio_playlist.h"
#include "game/radio_share.h"
#include "game/server_errors.h"
#include "game/shared_radio.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <thread>

namespace {
// A temporary music folder, removed when it goes out of scope.
class music_dir {
public:
    music_dir() {
        static int counter = 0;
        root_ = std::filesystem::temp_directory_path() / ("mmorpgolf_test_radio_share_" + std::to_string(++counter));
        std::error_code error;
        std::filesystem::remove_all(root_, error);
        std::filesystem::create_directories(root_, error);
    }
    music_dir(const music_dir&) = delete;
    music_dir& operator=(const music_dir&) = delete;
    ~music_dir() {
        std::error_code error;
        std::filesystem::remove_all(root_, error);
    }
    std::filesystem::path write(const std::string& name, const std::string& bytes) const {
        const std::filesystem::path file = root_ / name;
        std::error_code error;
        std::filesystem::create_directories(file.parent_path(), error);
        std::ofstream(file, std::ios::binary) << bytes;
        return file;
    }
    const std::filesystem::path& path() const { return root_; }

private:
    std::filesystem::path root_;
};

const std::string hash_a(64, 'a');
const std::string hash_b(64, 'b');

// A connected online game in room 7 as account 42, at server time 100 s.
game_state in_room() {
    game_state state = started_hole();
    state.play = play_mode::online;
    state.online.status = net_status::connected;
    state.online.account_id = 42;
    state.online.room = online_room{7, "practice_ground", 1, 1, place_kind::hub};
    state.online.room_ready = true;
    state.online.server_now = 100000000;
    return state;
}

std::vector<net_command> taken(game_state& state) {
    std::vector<net_command> commands = std::move(state.net_commands);
    state.net_commands.clear();
    return commands;
}
}

TEST_CASE("radio index: identical bytes match whatever their name; edited bytes do not; duplicates pick the first") {
    const music_dir folder;
    const auto first = folder.write("b song.mp3", "the same bytes");
    const auto renamed = folder.write("a copy/renamed.mp3", "the same bytes");
    const auto edited = folder.write("c edited.mp3", "the same bytes, tags edited");
    const std::vector<std::filesystem::path> songs = list_music_files(folder.path());
    REQUIRE(songs.size() == 3U);
    const music_hash_cache index = index_music(folder.path(), songs, {});
    REQUIRE(index.size() == 3U);
    CHECK(index.at("b song.mp3").hash == index.at("a copy/renamed.mp3").hash);
    CHECK(index.at("c edited.mp3").hash != index.at("b song.mp3").hash);
    CHECK(index.at("b song.mp3").hash == music_bytes_hash({'t', 'h', 'e', ' ', 's', 'a', 'm', 'e', ' ', 'b', 'y', 't', 'e', 's'}));
    CHECK(valid_track(index.at("b song.mp3").hash));
    const auto by_hash = songs_by_hash(folder.path(), songs, index);
    CHECK(by_hash.size() == 2U);
    // Of the two identical files, the first in natural order plays.
    CHECK(by_hash.at(index.at("b song.mp3").hash) == renamed);
    CHECK(read_music_hash_cache(write_music_hash_cache(index)).size() == 3U);
}

TEST_CASE("radio index: a changed file is hashed again, a deleted one is dropped, an unreadable one left out") {
    const music_dir folder;
    const auto song = folder.write("song.mp3", "one");
    const auto gone = folder.write("gone.mp3", "two");
    music_hash_cache index = index_music(folder.path(), list_music_files(folder.path()), {});
    REQUIRE(index.size() == 2U);
    const std::string before = index.at("song.mp3").hash;
    // A stale cache entry with the file's stamp would be trusted: the stamp is what is checked.
    music_hash_cache lying = index;
    lying["song.mp3"].hash = hash_a;
    CHECK(index_music(folder.path(), list_music_files(folder.path()), lying).at("song.mp3").hash == hash_a);
    folder.write("song.mp3", "one, but longer now");
    std::filesystem::remove(gone);
    index = index_music(folder.path(), list_music_files(folder.path()), lying);
    REQUIRE(index.size() == 1U);
    CHECK(index.at("song.mp3").hash != before);
    CHECK(index.at("song.mp3").hash != hash_a);
    // A song listed but no longer there (or unreadable) is left out, not an error.
    CHECK(index_music(folder.path(), {folder.path() / "missing.mp3"}, {}).empty());
    CHECK(!read_music_file(folder.path() / "missing.mp3"));
    // Damaged cache lines are skipped.
    CHECK(read_music_hash_cache("nonsense\n" + hash_b + "\tx\t1\tbad.mp3\n").empty());
}

TEST_CASE("radio timeline: where the song is from its anchor, paused or playing, never before its start") {
    radio_session session;
    session.track = hash_a;
    session.playing = true;
    session.position_ms = 30000;
    session.anchored_at_ms = 1000000;
    CHECK(radio_position_at(session, 1000000) == 30000);
    // An update that arrives late still says where the song is now.
    CHECK(radio_position_at(session, 1002500) == 32500);
    // A client clock estimate behind the anchor never runs the song backwards.
    CHECK(radio_position_at(session, 999000) == 30000);
    session.playing = false;
    CHECK(radio_position_at(session, 1100000) == 30000);
    session.position_ms = -5;
    CHECK(radio_position_at(session, 1100000) == 0);
    CHECK(radio_anchor(1000500, 1000000) == 1000000);
    CHECK(radio_anchor(999000, 1000000) == 999000);
}

TEST_CASE("radio rights: whoever sits in the cart starts or takes over from what they saw; the controller changes it freely") {
    const server_tuning& tuning = shipped_content().tuning.server;
    const std::int64_t now = 5000000;
    CHECK(check_radio_change(std::nullopt, 42, true, 0, hash_a, 0, now, now, tuning).empty());
    CHECK(check_radio_change(std::nullopt, 42, false, 0, hash_a, 0, now, now, tuning) == error_radio_not_seated);
    radio_session row;
    row.controller = 9;
    row.revision = 4;
    CHECK(check_radio_change(row, 42, true, 4, hash_a, 0, now, now, tuning).empty());
    CHECK(check_radio_change(row, 42, true, 3, hash_a, 0, now, now, tuning) == error_radio_changed);
    CHECK(check_radio_change(row, 42, false, 4, hash_a, 0, now, now, tuning) == error_radio_not_seated);
    // The controller needs no seat and no revision.
    CHECK(check_radio_change(row, 9, false, 0, hash_b, 1000, now, now, tuning).empty());
    // Bounded input.
    CHECK(check_radio_change(row, 9, false, 0, "../music/song.mp3", 0, now, now, tuning) == error_invalid_radio);
    CHECK(check_radio_change(row, 9, false, 0, std::string(64, 'A'), 0, now, now, tuning) == error_invalid_radio);
    CHECK(check_radio_change(row, 9, false, 0, hash_a, -1, now, now, tuning) == error_invalid_radio);
    CHECK(check_radio_change(row, 9, false, 0, hash_a, 7LL * 3600 * 1000, now, now, tuning) == error_invalid_radio);
    CHECK(check_radio_change(row, 9, false, 0, hash_a, 0, now + 60000, now, tuning) == error_invalid_radio);
    CHECK(check_radio_change(row, 9, false, 0, "", 0, now, now, tuning).empty());
}

TEST_CASE("radio sending: a new song or stop goes at once, the timeline when it drifts or is due, never too often") {
    const net_tuning& tuning = shipped_content().tuning.net;
    radio_session sent;
    sent.track = hash_a;
    sent.playing = true;
    sent.position_ms = 10000;
    sent.anchored_at_ms = 1000000;
    radio_session now = sent;
    now.anchored_at_ms = 1001000;
    now.position_ms = 11000;
    CHECK(radio_send_due(std::nullopt, now, 0.0f, tuning));
    CHECK(!radio_send_due(sent, now, 1.0f, tuning));
    CHECK(radio_send_due(sent, now, tuning.radio_update_seconds, tuning));
    radio_session sought = now;
    sought.position_ms = 40000;  // searched forward
    CHECK(radio_send_due(sent, sought, tuning.radio_min_update_seconds, tuning));
    CHECK(!radio_send_due(sent, sought, 0.0f, tuning));
    sought.position_ms = 2000;  // searched back
    CHECK(radio_send_due(sent, sought, tuning.radio_min_update_seconds, tuning));
    radio_session other = now;
    other.track = hash_b;
    CHECK(radio_send_due(sent, other, 0.0f, tuning));
    radio_session stopped = now;
    stopped.playing = false;
    CHECK(radio_send_due(sent, stopped, 0.0f, tuning));
    CHECK(!radio_send_due(stopped, stopped, 100.0f, tuning));
}

TEST_CASE("radio drift: small drift is tolerated, a large one searched once, not again until the correction has settled") {
    const net_tuning& tuning = shipped_content().tuning.net;
    CHECK(!radio_correction(10.0f, 10.0f + 0.5f * tuning.radio_drift_seconds, 100.0f, tuning));
    const auto jump = radio_correction(10.0f, 12.0f, 100.0f, tuning);
    REQUIRE(jump);
    CHECK(*jump == 12.0f);
    CHECK(radio_correction(12.0f, 10.0f, 100.0f, tuning));
    CHECK(!radio_correction(10.0f, 12.0f, 0.5f * tuning.radio_correction_seconds, tuning));
}

TEST_CASE("shared radio: my radio playing in the cart I sit in starts a shared one, then sends its song and timeline") {
    game_state state = in_room();
    my_radio mine;
    mine.cart = 42;
    mine.playing = true;
    // Still playing after I got out: mine alone.
    update_shared_radio(state, mine, 0.016f);
    CHECK(taken(state).empty());
    state.ride = cart_ride{};
    CHECK(!update_shared_radio(state, mine, 0.016f).follow);
    auto sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::set_cart_radio);
    CHECK(sent[0].cart_owner == 42U);
    CHECK(sent[0].room_id == 7U);
    CHECK(sent[0].radio.revision == 0U);
    // Waiting for the row: nothing more.
    update_shared_radio(state, mine, 0.016f);
    CHECK(taken(state).empty());
    // The row names me: my song goes as soon as it is on the air, and never its name or path.
    state.online.radios[42] = radio_session{42, 42, "", false, 0, 100000, 1};
    mine.track = hash_a;
    mine.on_air = true;
    mine.position_seconds = 1.5f;
    update_shared_radio(state, mine, 0.016f);
    sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].radio.track == hash_a);
    CHECK(sent[0].radio.playing);
    CHECK(sent[0].radio.position_ms == 1500);
    CHECK(sent[0].radio.anchored_at_ms == 100000);
    CHECK(sent[0].radio.revision == 1U);
    // An update refused: not sent again by itself until a while has passed.
    radio_refused(state);
    update_shared_radio(state, mine, 0.016f);
    CHECK(taken(state).empty());
    update_shared_radio(state, mine, state.tuning.net.radio_update_seconds);
    CHECK(taken(state).size() == 1U);
    // Playing on as sent: quiet until due.
    state.online.server_now += 1000000;
    mine.position_seconds = 2.5f;
    update_shared_radio(state, mine, 1.0f);
    CHECK(taken(state).empty());
    // Turned to another cart: this one ends for everyone.
    mine.cart = 77;
    update_shared_radio(state, mine, 0.016f);
    sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::leave_cart_radio);
    CHECK(sent[0].cart_owner == 42U);
    // Offline nothing is sent.
    game_state offline = started_hole();
    update_shared_radio(offline, mine, 0.016f);
    CHECK(offline.net_commands.empty());
}

TEST_CASE("shared radio: listening follows the row from where its timeline is, and says whether I have the song") {
    game_state state = in_room();
    state.online.radios[9] = radio_session{9, 9, hash_a, true, 60000, 99000, 3};
    // Sat in their cart: play joins.
    CHECK(press_shared_radio(state, 9, false) == shared_press::listening);
    auto sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::listen_cart_radio);
    CHECK(sent[0].radio.track.empty());
    state.online.radio_listeners[42] = radio_listener{42, 9, false};
    my_radio mine;
    // Joined late: from where the song is now, a second after its anchor.
    radio_steer steer = update_shared_radio(state, mine, 0.016f);
    REQUIRE(steer.follow);
    CHECK(*steer.follow == hash_a);
    REQUIRE(steer.follow_seconds);
    CHECK(near(*steer.follow_seconds, 61.0f));
    CHECK(steer.cart == 9U);
    CHECK(taken(state).empty());
    // My folder has it: the server hears so, once.
    mine.has_followed_track = true;
    update_shared_radio(state, mine, 0.016f);
    sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::listen_cart_radio);
    CHECK(sent[0].radio.track == hash_a);
    update_shared_radio(state, mine, 0.016f);
    CHECK(taken(state).empty());
    // Paused: silent where it stopped.
    state.online.radios[9].playing = false;
    steer = update_shared_radio(state, mine, 0.016f);
    CHECK(!steer.follow_seconds);
    // A new song I lack: never another song, and the server hears I lack it.
    state.online.radios[9] = radio_session{9, 9, hash_b, true, 0, 100000, 4};
    mine.has_followed_track = false;
    steer = update_shared_radio(state, mine, 0.016f);
    REQUIRE(steer.follow);
    CHECK(*steer.follow == hash_b);
    sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].radio.track.empty());
    // Play again leaves.
    CHECK(press_shared_radio(state, 9, false) == shared_press::listening);
    sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::leave_cart_radio);
    // The radio gone (its controller left): my radio is my own again.
    state.online.radios.clear();
    state.online.radio_listeners.clear();
    CHECK(!update_shared_radio(state, mine, 0.016f).follow);
}

TEST_CASE("shared radio: back or next takes it over from the revision I saw; a refusal is not asked again until pressed") {
    game_state state = in_room();
    state.online.radios[9] = radio_session{9, 9, hash_a, true, 0, 99000, 5};
    state.online.radio_listeners[42] = radio_listener{42, 9, true};
    CHECK(press_shared_radio(state, 9, true) == shared_press::taking_over);
    auto sent = taken(state);
    REQUIRE(sent.size() == 1U);
    CHECK(sent[0].type == net_command_type::set_cart_radio);
    CHECK(sent[0].radio.revision == 5U);
    // While it is asked, my radio is mine, not following the old row.
    my_radio mine;
    mine.cart = 9;
    mine.playing = true;
    CHECK(!update_shared_radio(state, mine, 0.016f).follow);
    CHECK(taken(state).empty());
    // Refused (someone changed it first): forgotten, and my radio follows again.
    radio_refused(state);
    CHECK(update_shared_radio(state, mine, 0.016f).follow);
    // My own cart's start refused: not asked again until I press its radio.
    game_state mine_refused = in_room();
    mine_refused.ride = cart_ride{};
    my_radio own;
    own.cart = 42;
    own.playing = true;
    update_shared_radio(mine_refused, own, 0.016f);
    REQUIRE(taken(mine_refused).size() == 1U);
    radio_refused(mine_refused);
    update_shared_radio(mine_refused, own, 0.016f);
    CHECK(taken(mine_refused).empty());
    CHECK(press_shared_radio(mine_refused, 42, false) == shared_press::mine);
    update_shared_radio(mine_refused, own, 0.016f);
    CHECK(taken(mine_refused).size() == 1U);
    // My own radio's controls with no other controller are mine, as offline.
    game_state offline = started_hole();
    CHECK(press_shared_radio(offline, 42, true) == shared_press::mine);
}
