// Two golfers sharing one cart's radio through the real server: the driver
// plays, the passenger listens along from the same place, a pause and a new
// song reach them, the passenger takes it over, a stale takeover is refused
// silently, and the radio ends for both when its controller turns it off.
// The radio's sound is the game's (audio/radio_stream.h); here each client's
// radio is what game/shared_radio.h is told and steers.
#include "check_runtime.h"
#include "game/cart_seats.h"
#include "game/golf_cart.h"
#include "game/hub_flow.h"
#include "game/mode_dispatch.h"
#include "game/radio_share.h"
#include "game/shared_radio.h"
#include "game/tee_times.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

namespace {
constexpr std::int64_t micros = 1000000;
const std::string song_a(64, 'a');
const std::string song_b(64, 'b');
const std::string song_c(64, 'c');

bool wait_for_clock(live_check& run, const std::int64_t at, const char* label) {
    const auto& s = run.state(0);
    while (s.online.server_now < at) {
        if (s.online.status != net_status::connected || s.online.server_now <= 0) { return run.require(label, false); }
        std::printf("waiting for %s: %.0f seconds\n", label, static_cast<double>(at - s.online.server_now) / micros);
        run.wait(std::min(30.0f, static_cast<float>(at - s.online.server_now) / micros + 0.05f));
    }
    return run.require(label, true);
}

// Walks round to `door`'s side of `owner`'s cart (0: mine) and into it until
// the server has me in the seat it leads to.
bool board(live_check& run, const std::size_t peer, const std::uint64_t owner, const cart_seat door, const cart_seat seat) {
    auto& s = run.state(peer);
    const auto pose = shown_cart(s, owner);
    if (!run.require("the cart to board is shown", pose.has_value())) { return false; }
    const glm::vec3 side = seat_side_direction(*pose, door);
    const float out = s.tuning.cart.body_half_width + 0.5f * s.tuning.cart.door_depth;
    // Round the cart's front, never through it, from wherever the bus left me.
    const glm::vec3 ahead = yaw_direction(pose->yaw) * 4.0f;
    if (!run.walk(peer, pose->position + ahead, 90) || !run.walk(peer, pose->position + ahead + side * (out + 3.0f), 30) ||
        !run.walk(peer, pose->position + side * (out + 3.0f), 30) || !run.walk(peer, pose->position + side * out, 30)) { return false; }
    const std::uint64_t account = s.online.account_id;
    const std::uint64_t row_owner = owner == 0 ? account : owner;
    auto& input = run[peer].input;
    const bool seated = run.until([&] {
        input.forward_held = !s.ride;
        input.look_yaw = s.ride ? 0.0f : wrap_angle(yaw_towards(s.player.position, pose->position) - s.player.yaw);
        const auto row = s.online.carts.find(row_owner);
        return s.ride && s.ride->confirmed && !s.ride->step && row != s.online.carts.end() &&
            (seat == cart_seat::driver ? row->second.driver : row->second.passenger) == account;
    }, 20.0f);
    input = {};
    return run.require(seat == cart_seat::driver ? "walking into my cart's door seats me at its wheel"
                                                 : "walking into their passenger door seats me beside them", seated);
}

bool same_row(const radio_session& row, const std::uint64_t controller, const std::string& track, const bool playing) {
    return row.controller == controller && row.track == track && row.playing == playing;
}
}

bool check_radio(live_check& run) {
    auto& driver = run.state(0);
    auto& rider = run.state(1);
    run[0].client.join_course(online_hub_course);
    run[1].client.join_course(online_hub_course);
    if (!run.require("two complete hub snapshots", run.until([&] {
        return run[0].adopted_room && run[1].adopted_room && driver.online.room_ready && rider.online.room_ready;
    }))) { return false; }
    if (!run.require("the course has carts", run.course_has_carts())) { return false; }

    // One tee time for both, the driver with a cart, the rider carrying.
    if (!run.walk(0, driver.world.hub->book.position) || !run.open(0)) { return false; }
    const auto bus_early = driver.tuning.server.bus_early_minutes * minute_micros;
    const hub_clock clock{driver.tuning.sky_clock, static_cast<double>(driver.hub_sky.utc_offset_hours)};
    for (const auto at : tee_times(driver.online.server_now, driver.tuning.server, clock)) {
        if (at - bus_early > driver.online.server_now + minute_micros) { run.due = at; break; }
    }
    if (!run.require("a tee time ahead", run.due != 0) || !run.book(0, run.due, true)) { return false; }
    if (!run.walk(1, rider.world.hub->book.position + glm::vec3(1.6f, 0, 0)) || !run.open(1) || !run.book(1, run.due, false)) { return false; }
    if (!wait_for_clock(run, run.due - bus_early, "the group's bus window opens on the server clock")) { return false; }
    for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
        if (!run.walk(i, run.state(i).area.bus->position) || !run.travel(i, run.course)) { return false; }
    }
    const std::uint64_t a0 = driver.online.account_id;
    const std::uint64_t a1 = rider.online.account_id;
    if (!run.require("the driver's cart is in the world for both", run.until([&] {
        return driver.online.carts.count(a0) && rider.online.carts.count(a0);
    }))) { return false; }
    if (!board(run, 0, 0, cart_seat::driver, cart_seat::driver) ||
        !board(run, 1, a0, cart_seat::passenger, cart_seat::passenger)) { return false; }

    // Each client's own radio as the game would tell it, a song's place
    // running on with real time, and what the shared radio steers it to.
    std::array<my_radio, 2> mine{};
    std::array<radio_steer, 2> steer{};
    std::array<std::chrono::steady_clock::time_point, 2> song_started{};
    const auto play = [&](const std::size_t peer, const std::string& track) {
        mine[peer].cart = a0;
        mine[peer].playing = true;
        mine[peer].on_air = true;
        mine[peer].track = track;
        song_started[peer] = std::chrono::steady_clock::now();
    };
    const auto radios = [&](const std::function<bool()>& done, const float seconds = 15.0f) {
        return run.until([&] {
            for (const std::size_t i : {std::size_t{0}, std::size_t{1}}) {
                if (mine[i].on_air) {
                    mine[i].position_seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - song_started[i]).count();
                }
                steer[i] = update_shared_radio(run.state(i), mine[i], 0.02f);
            }
            return done();
        }, seconds);
    };
    const auto row_for_both = [&](const std::uint64_t controller, const std::string& track, const bool playing) {
        const auto a = driver.online.radios.find(a0);
        const auto b = rider.online.radios.find(a0);
        return a != driver.online.radios.end() && b != rider.online.radios.end() &&
            same_row(a->second, controller, track, playing) && same_row(b->second, controller, track, playing);
    };

    // The driver plays: the cart's radio is shared, on the server's clock.
    play(0, song_a);
    if (!run.require("the driver's playing radio becomes the cart's shared radio, seen by both",
        radios([&] { return row_for_both(a0, song_a, true); }))) { return false; }

    // The rider presses play: listening along, from where the driver's song is.
    if (!run.require("the rider's play joins listening", press_shared_radio(rider, a0, false) == shared_press::listening)) { return false; }
    if (!run.require("the rider listens to the shared song, the server told they lack it",
        radios([&] {
            const auto row = driver.online.radio_listeners.find(a1);
            return steer[1].follow == song_a && row != driver.online.radio_listeners.end() && row->second.cart_owner == a0 &&
                !row->second.has_track;
        }))) { return false; }
    radios([] { return false; }, 2.0f);
    const float apart = steer[1].follow_seconds ? std::abs(*steer[1].follow_seconds - mine[0].position_seconds) : 99.0f;
    std::printf("  rider's timeline against the driver's song: %.3f s apart\n", static_cast<double>(apart));
    if (!run.require("the rider follows from the driver's place in the song",
        apart < 2.0f * driver.tuning.net.radio_drift_seconds)) { return false; }
    mine[1].has_followed_track = true;
    if (!run.require("the rider having the song reaches the driver", radios([&] {
        const auto row = driver.online.radio_listeners.find(a1);
        return row != driver.online.radio_listeners.end() && row->second.has_track;
    }))) { return false; }

    // Paused, then a new song: both reach the rider.
    mine[0].on_air = false;
    mine[0].track.clear();
    if (!run.require("the driver's pause stops the rider's song", radios([&] {
        return row_for_both(a0, "", false) && !steer[1].follow_seconds;
    }))) { return false; }
    play(0, song_b);
    if (!run.require("the driver's next song reaches the rider", radios([&] {
        return row_for_both(a0, song_b, true) && steer[1].follow == song_b && steer[1].follow_seconds;
    }))) { return false; }

    // The rider presses next: theirs now, and the driver listens on.
    const std::uint64_t seen_revision = driver.online.radios.at(a0).revision;
    if (!run.require("the rider's next takes the radio over", press_shared_radio(rider, a0, true) == shared_press::taking_over)) { return false; }
    mine[1] = my_radio{};
    play(1, song_c);
    if (!run.require("taken over: the rider controls it, the driver listens to the rider's song", radios([&] {
        const auto listening = rider.online.radio_listeners.find(a0);
        return row_for_both(a1, song_c, true) && listening != rider.online.radio_listeners.end() &&
            listening->second.cart_owner == a0 && steer[0].follow == song_c;
    }))) { return false; }

    // A takeover from the revision before is refused, and nothing is shown.
    driver.notice.reset();
    net_command stale;
    stale.type = net_command_type::set_cart_radio;
    stale.cart_owner = a0;
    stale.radio.revision = seen_revision;
    stale.radio.anchored_at_ms = driver.online.server_now / 1000;
    run.send(0, stale);
    if (!run.refusal(0, reducer_set_cart_radio, error_radio_changed)) { return false; }
    radios([] { return false; }, 0.5f);
    if (!run.require("the stale takeover shows nothing and leaves the rider's radio as it was",
        !driver.notice && row_for_both(a1, song_c, true))) { return false; }

    // The rider turns it off: gone for both, and the driver's radio is theirs again.
    leave_shared_radio(rider);
    mine[1] = my_radio{};
    if (!run.require("the controller turning it off ends it for both", radios([&] {
        return driver.online.radios.empty() && rider.online.radios.empty() && driver.online.radio_listeners.empty() &&
            rider.online.radio_listeners.empty() && !steer[0].follow;
    }))) { return false; }
    const auto unexpected = [&](const std::size_t peer) {
        const auto& failures = run[peer].failures;
        return std::any_of(failures.begin(), failures.end(), [](const reducer_failure& f) { return f.reducer.find("radio") != std::string::npos; });
    };
    return run.require("no other radio command was refused", !unexpected(0) && !unexpected(1));
}
