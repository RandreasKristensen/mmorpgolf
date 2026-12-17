#pragma once

// A cart radio listened to together online: its controller plays a song from
// their own music folder and the server keeps only that file's SHA-256 and
// where it is in it (a cart_radio row); listeners play their own identical
// file (the same bytes, whatever its name) from the same place, or nothing.
// No song, name or folder ever leaves a player's machine. The timeline,
// control rights and timing decisions, pure: shared by the game and the module.

#include "game/game_tuning.h"

#include <cstdint>
#include <optional>
#include <string>

// A cart's shared radio (its cart_radio row): who controls it, the song's
// hash (lowercase hex; empty while no song is on), playing or not, and at
// `position_ms` into it at `anchored_at_ms` on the server's clock.
struct radio_session {
    std::uint64_t cart_owner = 0;
    std::uint64_t controller = 0;
    std::string track;
    bool playing = false;
    std::int64_t position_ms = 0;
    std::int64_t anchored_at_ms = 0;
    std::uint64_t revision = 0;  // every accepted change raises it
};

// Someone listening along (a radio_listener row) to the radio in
// `cart_owner`'s cart, and whether they have its song.
struct radio_listener {
    std::uint64_t account_id = 0;
    std::uint64_t cart_owner = 0;
    bool has_track = false;
};

// The server's refusals of radio changes. Never shown to players: the radio
// just stays as the server has it.
inline constexpr const char* error_radio_not_seated = "radio_not_seated";
inline constexpr const char* error_radio_changed = "radio_changed";
inline constexpr const char* error_radio_off = "radio_off";
inline constexpr const char* error_invalid_radio = "invalid_radio";

// 64 lowercase hex digits, or empty for no song.
bool valid_track(const std::string& track);

// How far into its song `session` is at `now_ms` (server clock); never before its start.
std::int64_t radio_position_at(const radio_session& session, std::int64_t now_ms);

// The server: a change asking for `track` at `position_ms` at `at_ms`, from
// `caller`, sat in the cart or not, against the row as it is (none: the radio
// is off). Empty when allowed, else the refusal's id (above).
// The controller changes it freely; anyone else sat in the cart takes it
// over only from the revision they saw.
std::string check_radio_change(const std::optional<radio_session>& row, std::uint64_t caller, bool seated,
                               std::uint64_t base_revision, const std::string& track, std::int64_t position_ms,
                               std::int64_t at_ms, std::int64_t now_ms, const server_tuning& tuning);
// The server's clock the timeline is anchored at: the controller's estimate, never in the future.
std::int64_t radio_anchor(std::int64_t at_ms, std::int64_t now_ms);

// The controller: whether the radio as it plays now (`now`, anchored at the
// current server time) should be sent, given what was sent last (`sent`) that
// long ago. A changed song or start/stop goes at once; the timeline when it
// drifts or is due.
bool radio_send_due(const std::optional<radio_session>& sent, const radio_session& now, float since_sent,
                    const net_tuning& tuning);

// A listener: where to search to (seconds into the song) when the song
// playing at `measured` should be at `wanted`, the last correction
// `since_correction` ago; none while near enough or too soon after the last.
std::optional<float> radio_correction(float measured, float wanted, float since_correction, const net_tuning& tuning);
