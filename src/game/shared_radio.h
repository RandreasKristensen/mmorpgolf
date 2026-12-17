#pragma once

// My part in the cart radios shared online (game/radio_share.h), from my
// room's cart_radio and radio_listener rows. Whoever sits in a cart controls
// its radio by playing it: my own radio playing in a cart with no shared
// radio starts one, and I send its song's hash and timeline while I control
// it. Sat in a cart whose radio someone else controls, play/stop joins or
// leaves listening, and back or next takes it over from the revision I saw
// (they listen on); mix and volume stay my own. Listening, my radio follows
// the row: my own file with that song's bytes, from where the timeline has
// it, or nothing when my folder lacks it (never another song); whether I
// have it goes to the server with each song. A radio ends with its cart or
// its controller leaving, or the controller turning it off elsewhere. Offline
// none of this runs: the radio is mine alone. Game code: it pushes
// net_commands and reads `online`.

#include "game/radio_share.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

struct game_state;

struct shared_radio_sync {
    std::optional<radio_session> sent;  // what I last sent as controller
    float since_sent = 0.0f;
    // The cart whose radio I asked to start or take over, until its row names me.
    std::optional<std::uint64_t> pending;
    float pending_seconds = 0.0f;
    // A cart whose start was refused: not asked again until I press its radio.
    std::optional<std::uint64_t> declined;
    // The cart whose radio I left, until its row is gone.
    std::optional<std::uint64_t> leaving;
    // Listening: the song and whether I have it, as last told the server.
    std::optional<std::pair<std::string, bool>> reported;
    // After a refusal, nothing is sent by itself until this has run out.
    float quiet_seconds = 0.0f;
};

// My own radio as it plays: from whose cart (an account; none when it plays
// from none), playing or stopped, and its song on the air.
struct my_radio {
    std::optional<std::uint64_t> cart;
    bool playing = false;
    std::string track;  // empty while no song is on the air
    bool on_air = false;
    float position_seconds = 0.0f;
    bool has_followed_track = false;  // listening: my folder has the song
};

// What my radio should do: follow a shared song (its hash, where it is now,
// none while paused, and the cart it is heard from), or play my own.
struct radio_steer {
    std::optional<std::string> follow;
    std::optional<float> follow_seconds;
    std::uint64_t cart = 0;
};

// Online, once a frame.
radio_steer update_shared_radio(game_state& state, const my_radio& mine, float dt);

// What a press on the radio of `cart`'s cart (an account), where I sit, did.
enum class shared_press {
    mine,          // my own radio's control, as offline
    listening,     // joined or left listening: my own radio stops
    taking_over,   // asked to take it over: my own radio starts and skips
};
// Online; `skip` for back and next (tapped or held), else play/stop.
shared_press press_shared_radio(game_state& state, std::uint64_t cart, bool skip);

// Leaving the radio I control or listen to, as my own radio stops (leaving the course).
void leave_shared_radio(game_state& state);

// A radio command was refused: forget what was waiting on it and wait a
// while before sending again. Nothing is shown: the radio stays as the server has it.
void radio_refused(game_state& state);
