#pragma once

// The other players in my room as this client shows them (presentation
// only, never results): each carried on along their last motion with the
// game's own movement (extrapolate_motion), at most
// net.remote_extrapolation_seconds, on the ground, with a new motion blending
// in (over cart.step_seconds stepping into or out of a cart), turning as they
// turn (aiming too); riding in a cart, sat in its passenger seat as the cart
// is shown (game/golf_cart.h); what they smoke and drink, with the local
// player's timings; crouched reading the green as their motion says;
// addressing their ball, stood to the setup their motion sent; their shots played back from the server's events; their balls.
// While the connection is down everything stands still.

#include "game/game_state.h"
#include "game/net_types.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

void update_remote_players(game_state& state, float dt);

// The course a shot the server played flies on here: the weather at its
// shot_at and the flags as they were.
shot_course room_shot_course(const game_state& state, const room_shot& shot);

// A shot the server played, simulated here from its event as the server
// simulated it: its record (setup, dice and snapshot), the golfer as the
// server played them, in that course, bit for bit.
shot_result room_shot_result(const game_state& state, const room_shot& shot, const std::vector<flight_contact>& contacts = {},
                             const std::vector<flag_change>& flag_changes = {});

// A contact the server has settled on a shot playing here (mine or another's):
// the shot is replayed with it (replay_contacts) and the ball blends to its
// new path over net.shot_correction_seconds. False when no such shot plays.
bool meet_room_contact(game_state& state, const room_contact& met);
// The flag changes a shot playing here is shown with: the server's rows and
// my own prediction after them (game/flag_shots.h).
std::vector<flag_change> shown_flag_changes(const std::vector<flag_change>& rows, const std::optional<flag_change>& predicted);
// A shot playing here rebuilt from its rows (and prediction), the ball
// blending from `drawn` to its new path.
void replay_from_rows(const game_state& state, shot_playback& playing, const glm::vec3& drawn);
void replay_from_rows(const game_state& state, remote_shot& playing, const glm::vec3& drawn);
// A flag handled while a shot playing here moved (a flag_change_event row):
// the same, with the change. False when no such shot plays.
bool meet_room_flag_change(game_state& state, const room_flag_change& made);

// Plays another player's shot from the server's event, ending where the
// server says it rests: their club comes down from the top of its
// backswing and the ball leaves at impact, as theirs left when the server's
// answer reached them. Their shot still playing, if any, plays on as a loose
// shot (game/loose_shots.h): that ball is a spare now. Its strike and its
// events are heard from where they happen.
void start_remote_shot(game_state& state, const room_shot& shot);
// One frame of a remote or loose shot: the strike, its events and its trail.
// False once its trail has faded (the shot is done with).
bool play_remote_shot(game_state& state, remote_shot& shot, float dt);

// Another player addressing their ball (motion_mode::address or swing), as
// shown: the setup they stand to (their ball, the club in their hand, their
// hand and the dials their motion sent), and their club raised as far as
// `club_raise` (as append_swing_club draws mine). Their swing goes back on
// their club's tempo (game/swing.h) from when it reached the server, waits
// at the top of the sent backswing for their shot, as their own game does,
// then comes down as the shot was struck and continues to a held finish.
struct remote_address {
    shot_setup setup;
    float club_raise = 0.0f;
};
// Address, takeback, downswing and finish, until they move away or address again.
std::optional<remote_address> remote_address_pose(const game_state& state, std::uint64_t account);

// Where a remote shot's ball is `shot.elapsed` into it.
glm::vec3 remote_shot_position(const remote_shot& shot);
bool remote_shot_playing(const remote_shot& shot);

// Others' balls: where their shot is while it plays, else where it rests;
// everyone's spares at rest (loose shots are drawn from game/loose_shots.h).
struct shown_ball {
    std::uint64_t account_id = 0;
    glm::vec3 position{0.0f};
};
std::vector<shown_ball> remote_balls(const game_state& state);

// What another player is to me, which colours their name tag.
enum class player_relationship { unknown, grouped };
player_relationship relationship_to(const game_state& state, const room_player& player);

// The nearest other player in my room within `distance` of me (XZ), as shown,
// wherever either of us plays.
std::optional<std::uint64_t> nearest_player(const game_state& state, float distance);
