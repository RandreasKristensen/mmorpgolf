#pragma once

// The whole mutable game: owned by app, passed by reference, never global.
// Course flow (starting courses and holes, completing them) is in
// game/course_session.h; this file is the per-frame update.

#include "game/address_view.h"
#include "game/relief.h"
#include "game/ball_kind.h"
#include "game/contact_blend.h"
#include "game/bag_handling.h"
#include "game/bag_view.h"
#include "game/bag_sync.h"
#include "game/bag_place.h"
#include "game/club_definition.h"
#include "game/course_definition.h"
#include "game/hub_definition.h"
#include "game/course_map_view.h"
#include "game/course_world_definition.h"
#include "game/game_content.h"
#include "game/game_input.h"
#include "game/game_tuning.h"
#include "game/shared_radio.h"
#include "game/golf_cart.h"
#include "game/green_flags.h"
#include "game/care_rules.h"
#include "game/ground_marks.h"
#include "game/movement_marks.h"
#include "game/hole_data.h"
#include "game/effect_catalog.h"
#include "game/flight_line.h"
#include "game/item_catalog.h"
#include "game/loadout.h"
#include "game/message_severity.h"
#include "game/motion_sync.h"
#include "game/net_types.h"
#include "game/play_area.h"
#include "game/rangefinder.h"
#include "game/reward_rules.h"
#include "game/ride_sync.h"
#include "game/round_state.h"
#include "game/save_data.h"
#include "game/pacing.h"
#include "game/shot_number.h"
#include "game/shot_setup.h"
#include "game/shot_simulation.h"
#include "game/spare_ball.h"
#include "game/swing.h"
#include "game/weather.h"
#include "game/world_word.h"
#include "physics/body_collision.h"
#include "physics/cart_fall.h"
#include "physics/terrain.h"
#include "physics/tree_body.h"
#include "profiling/profiling.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

enum class game_mode {
    walking,
    addressing,  // standing over my ball: game_state::address
    following_shot
};

struct player_state {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;  // where I face and look; see yaw_direction in physics/vector_math.h
    // How the player moved this frame, on foot or in a cart.
    float speed = 0.0f;      // m/s along yaw + move_angle, negative backwards
    float turn_rate = 0.0f;  // rad/s, positive turns towards +X like yaw
    // Off yaw while stepping sideways, in [-pi/2, pi/2]: positive left.
    float move_angle = 0.0f;
    // Up and down on foot: on the ground, or in the air hopping or falling
    // off an edge (game/player_jump.h); its y is the position's.
    vertical_body vertical;
    // On foot, pressed against something standing (game/body_contact.h).
    bool against_obstacle = false;
    // My fixed steps on foot (game/walking.h): the time not stepped yet, a
    // hop pressed for the next step, and how the last step moved me, which
    // frames without a step carry on.
    float unstepped_seconds = 0.0f;
    bool hop_pending = false;
    float step_speed = 0.0f;
    float step_move_angle = 0.0f;
    hop_chain chain;  // bunny hopping (game/movement_step.h)
    // F pressed or let go and my bag moved in the air, kept for when I
    // land: nothing is begun or taken up mid-air.
    bool interact_on_landing = false;
    bool release_on_landing = false;
    bool move_bag_on_landing = false;
};

// Where I look beyond my yaw, first person. Presentation, but set from
// game_input like the yaw it adds to.
struct look_state {
    float pitch = 0.0f;     // radians, positive up
    float head_yaw = 0.0f;  // sat in a cart: turned from its heading, radians
};

// An item being used (game/item_catalog.h), shown from its first frame for
// its seconds_per_use, mine and other players' alike. Presentation: what a
// use earns and does is mode_dispatch's, by the shared clock.
struct item_use_shown {
    std::string item;
    float elapsed = 0.0f;
    std::int64_t used_at = 0;  // others': their item_in_use row's start (server time)
};

// Plays `use` on for `dt`; it ends after its item's seconds_per_use.
void tick_item_use(std::optional<item_use_shown>& use, const item_catalog& items, float dt);

// Each hole where it sits on the course (play area coordinates, authored heights).
struct course_hole {
    glm::vec3 tee_position{0.0f};
    glm::vec3 pin_position{0.0f};
    int par = 0;
};

// Where my ball is. A shot in flight is game_state::shot, and the ball's
// position follows it meanwhile. Its life: in my pocket (no ball) -> teed on
// hole N -> at rest <-> in flight -> in its cup -> picked up -> pocket.
enum class ball_place {
    teed,
    at_rest,
    in_cup
};

struct my_ball {
    std::optional<std::size_t> hole;  // absent for a hub practice ball
    glm::vec3 position{0.0f};
    int strokes = 0;
    ball_place place = ball_place::teed;
    ball_kind kind = ball_kind::scored;
    std::optional<std::size_t> tee_mat = std::nullopt;
    // When it was first put on the ground, as spare_ball::placed_at counts it.
    std::int64_t placed_at = 0;
    hole_tally tally{};  // offline, a scored ball's shots so far (game/statistics.h)
    relief_context relief{};
};

// How long each dial key has been held at address, seconds; negative while
// it is up (shot_setup.h dial_steps); and a left-drag's counts not yet a
// step.
struct dial_holds {
    float aim_left = -1.0f;
    float aim_right = -1.0f;
    float face_open = -1.0f;
    float face_close = -1.0f;
    float ball_left = -1.0f;  // on the screen, looking down
    float ball_right = -1.0f;
    float longer = -1.0f;
    float shorter = -1.0f;
    float pull_x = 0.0f;
    float pull_y = 0.0f;
};

// Standing over my ball (game/address_play.h): the setup, where my head
// looks, an R turn under way, and the swing once it starts.
// It stays as it was through the shot, which the follow camera watches
// from where it was hit.
// How a setup would start, as the OSD shows it at address
// (game/address_play.h refresh_shot_preview): its start line.
struct shot_preview {
    shot_setup setup;  // what it previews
    std::vector<glm::vec3> line;
};

struct address_state {
    shot_setup setup;
    bool approaching = false;
    // How far I am still bent over the ball after impact (1 at address, 0
    // upright; address_play.h body_after_shot); only deliberate action releases it.
    float posture = 0.0f;
    std::optional<shot_preview> preview;
    address_look look;
    std::optional<look_snap> snap;
    dial_holds holds;
    // How far a swipe has gone, in whole swipes (right
    // positive), and seconds since the swipe right took the club back
    // towards setup.backswing, until the swipe left.
    float swipe = 0.0f;
    std::optional<float> meter_elapsed;
    std::int64_t swing_started_at = 0;  // presentation: predicted, then acknowledged server time
    // Seconds into the swing since the downswing started from the top
    // (tempo.back_seconds in).
    std::optional<float> swing_elapsed;
    // Presentation after impact, independent of how soon the ball stops.
    std::optional<float> follow_elapsed;
    // Online, the server's answer to my swing: the shot it played, launched
    // at impact. Until it comes the swing holds at its top.
    std::optional<room_shot> answer;
};

// A simulated shot shown over real time, followed by the camera until the
// ball stops, or I move or act; it
// plays on while I walk.
struct shot_playback {
    shot_result result;
    float elapsed = 0.0f;
    std::size_t next_event = 0;   // first of result.events not played yet
    // Online: where the server says it rests, less where it played to here;
    // blended in over the playback.
    glm::vec3 correction{0.0f};
    // The shot as struck (online: as the server played it) and the contacts
    // it has met so far (online: ball_contact_event rows): each rebuilds the
    // result from them and blends from where the ball was drawn.
    std::optional<room_shot> source;
    std::vector<flight_contact> contacts;
    std::vector<flag_change> flag_changes;  // flags handled while it moved (game/flight_flags.h)
    // Online: a flag I handled while it moved, shown until the server's row
    // (game/flag_shots.h); `predicted_flag_at` the shot's elapsed then.
    std::optional<flag_change> predicted_flag;
    float predicted_flag_at = 0.0f;
    contact_blend blend;
    contact_watch watch;
};

// Online: my ball moving to where the server says it rests, after its shot
// has played here.
struct ball_blend {
    glm::vec3 from{0.0f};
    glm::vec3 to{0.0f};
    float elapsed = 0.0f;
};

// Online: what the server has said about the hole my ball is played on.
struct online_hole_state {
    bool entered = false;  // it has my ball in play on this hole
};

// Another player in my room as shown here (presentation only): carried on
// along their last motion, a new motion blending in.
struct remote_avatar {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    motion_mode mode = motion_mode::idle;
    std::int64_t motion_at = 0;      // the motion followed (server time)
    glm::vec3 correction{0.0f};      // shown minus followed when that motion arrived
    float correction_seconds = 0.0f;  // the blend's length: longer stepping into or out of a cart
    float correction_left = 0.0f;    // seconds of the blend still to run
    // When I first saw them (server time): uses and handling begun before
    // resume silently, part way through.
    std::int64_t seen_from = 0;
    // What they smoke and drink, from their item_in_use rows, and the start of
    // the latest use of each shown: one never plays twice.
    std::optional<item_use_shown> smoking;
    std::optional<item_use_shown> drinking;
    std::int64_t smoked_at = 0;
    std::int64_t drank_at = 0;
    // The takeback their last shot was hit from: downswing and finish use that shot.
    std::int64_t hit_swing_started_at = 0;
    // Up and down as shown: hopping when a motion of theirs came from the
    // air, falling off what they walk off (game/player_jump.h).
    vertical_body vertical;
    // Their bag row as last shown, and the handling it says they are in
    // (game/bag_handling.h), from its start.
    std::optional<room_bag> bag_seen;
    std::optional<bag_handling> handling;
    // Crouched reading the green as shown, 0 standing .. 1 down, going down
    // and up over green_read.crouch_seconds as my own crouch does.
    float crouch = 0.0f;
    // Looking back from a cart seat, from their gaze (game/seat_look.h).
    seat_look look{};
};

// Another player's shot playing back here, from the server's event: the
// club comes down first (elapsed below zero), and the ball leaves at impact,
// as mine leaves after the server's answer. Also a loose shot, mine or
// another's (game/loose_shots.h).
struct remote_shot {
    shot_setup input;
    shot_result result;
    glm::vec3 correction{0.0f};  // the server's rest less this simulation's
    std::optional<room_shot> source;  // see shot_playback
    std::vector<flight_contact> contacts;
    std::vector<flag_change> flag_changes;
    std::optional<flag_change> predicted_flag;
    float predicted_flag_at = 0.0f;
    contact_blend blend;
    contact_watch watch;
    float elapsed = 0.0f;
    std::size_t next_event = 0;  // first of result.events not heard yet
    flight_line trail;
    std::uint64_t spare_id = 0;  // offline, a loose shot's spare (online the spare's row names the shot)
};

// A failure (error) or a delayed operation (status). Ordinary consequences
// are world_word entries. Every producer names its severity.
struct game_notice {
    std::string text_key;
    float age = 0.0f;
    message_severity severity;
};

// A "+XP" popup. Age runs to tuning.xp_drops.lifetime_seconds.
struct xp_drop {
    std::string skill_id;
    std::int64_t xp = 0;
    float age = 0.0f;
};

// My shot's number, popped up as it is struck (game/shot_number.h). Age
// runs to tuning.shot_numbers.lifetime_seconds.
struct shot_number_popup {
    shot_number number;
    float age = 0.0f;
};

enum class audio_event_type {
    swing_start,
    club_hit,
    ball_land,
    ball_hit,  // anything but the ground: `hit` says what
    ball_cup,
    club_change,
    bag_moved,
    cart_start,
    cart_crash,
    cart_tip,
    cart_sink,
    cart_righted,
    player_bump,
    item_use,
    boarding_call,  // the starter's PA: a chime and the call for a departure
    bus_horn,       // the hub bus's last call
    dap_slap        // two palms meeting in a dap
};

// Game code pushes these (game/world_sounds.h); app plays them
// (audio/sound_ids.h) from where they happen and clears them.
struct audio_event {
    audio_event_type type = audio_event_type::swing_start;
    glm::vec3 position{0.0f};
    terrain_material material = terrain_material::fairway;  // ball_land only
    shot_event_kind hit = shot_event_kind::tree_hit;         // ball_hit only
    std::string sound;  // club_hit and item_use: the club's or the item's
};

// Terrain-anchored positions of static objects, so a frame does not resample
// them. Rebuilt whenever terrain_render_revision changes; every code path that
// changes `area`, `world` or `holes` bumps it (see mark_terrain_render_dirty).
// Nothing here depends on which hole my ball is on.
struct static_anchor_cache {
    bool valid = false;
    std::uint64_t revision = 0;
    std::vector<glm::vec3> tees;  // one per hole
    std::vector<glm::vec3> pins;  // one per hole
    std::vector<tree_body> trees;
    std::vector<glm::vec3> collectibles;  // one per course world collectible, available or not
};

struct relief_selection {
    relief_kind choice = relief_kind::replay;
    glm::vec3 drop{0.0f};
    std::optional<relief_result> submitted;
};

enum class hub_screen { none, book, bus };

// How far a departure has got towards leaving (game/boarding.h).
enum class boarding_phase { waiting, boarding, last_call, gone };

struct hub_flow_state {
    hub_screen screen = hub_screen::none;
    std::string travel_course;
    std::optional<net_command_type> ball_request;
    std::uint64_t ball_updates = 0;
    // The spare a pending pick_up_ball or play_ball names; 0 for the ball in play.
    std::uint64_t ball_target = 0;
    // The departures whose boarding the PA has called, by time, and how far
    // each has got (game/boarding.h); a call is made once, at the change.
    std::map<std::int64_t, boarding_phase> boarding_seen;
    float ball_wait_seconds = 0.0f;
};

// F held at my ball or a flag: for how long since the hold began or the last
// lift, and whether it has lifted a ball or worked the flag (game/ball_lift.h).
struct ball_hold {
    float seconds = 0.0f;
    bool lifted = false;
};

// A dap I sent and the server has not answered: my offer to `account`, or my
// acceptance of theirs (only that holds my walking).
struct dap_request {
    std::uint64_t account = 0;
    bool accept = false;
    std::int64_t sent_at = 0;  // server UTC microseconds
};

struct game_state {
    std::optional<tee_reservation_info> offline_booking;
    bool offline_preparing = false;
    std::optional<dap_request> dap_pending;
    std::set<std::uint64_t> daps_heard;  // pairs whose slap has sounded
    hub_flow_state hub_flow;
    std::optional<ball_hold> ball_holding;
    bool results_dismissed = false;
    // Content, copied in when the state is made. Never changed by play.
    std::string asset_root;
    game_tuning tuning;
    prop_catalog hub_props;
    std::vector<club_definition> clubs;
    reward_rules rewards;
    skill_catalog skills;
    pixel_icon_catalog icons;
    achievement_catalog achievements;
    std::map<std::string, std::string> course_names;  // every course's name by id: titles and the book
    item_catalog items;
    effect_catalog event_effects;
    loadout default_loadout;

    // The course and the ground under the player.
    place_kind kind = place_kind::course;
    place_definition place;
    std::optional<hub_definition> hub;
    // The hub's sky: tee times read on its clock wherever I am (core/tee_book.h).
    course_sky hub_sky;
    std::vector<hole_data> course_holes;  // as authored, in hole coordinates
    std::optional<round_state> round;
    course_world_definition world;
    std::vector<course_hole> holes;  // empty until a course starts
    play_area area;                  // the whole course
    // The greens' flags out of their cups (game/green_flags.h): every flag
    // is in when a course starts; never saved. Online the room's, as its
    // green_flag rows have them.
    std::vector<flag_out> flags_out;
    // What play has left on this place's ground (game/ground_marks.h, game/course_care.h):
    // offline kept in the save per place; online the room's rows.
    place_marks marks;
    // What I hold to care for the course (game/care_rules.h); emptied on leaving the place.
    care_hands care;
    // What I am putting right just now, until it is done or I walk off (game/course_care.h).
    std::optional<care_work> care_work;
    // When I last struck a ball (shared clock): my marks but divot holes made since pay no care XP.
    std::int64_t last_stroke_ms = 0;
    // Offline: the footprints my feet and the ruts my cart's tyres are laying (game/movement_marks.h).
    mark_trail foot_trail;
    mark_trail cart_trail;
    // Holding F braced against my cart's end to push it (game/cart_push.h).
    std::optional<cart_brace> pushing_cart;

    // Offline or online, fixed from the menu until the player returns to it.
    // Progress changes only go through game/mode_dispatch.h, which keeps the
    // two apart: offline touches `save`, online pushes `net_commands`.
    play_mode play = play_mode::offline;

    // The offline save. `save_requested` asks app to write it (hole and course
    // completion); app clears it.
    save_data save;
    bool save_requested = false;
    // Offline: I was knocked out (game/knockout.h); app takes it, saves and
    // returns to the main menu with the message. Online the server ends my
    // session and net_client reports net_failure_knocked_out.
    bool knocked_out = false;

    // Online only. The network client sends and clears `net_commands`, and
    // fills `online` from the server.
    std::vector<net_command> net_commands;
    online_view online;
    motion_sync_state motion_sync;
    online_hole_state online_hole;
    std::optional<ball_blend> ball_correction;
    std::map<std::uint64_t, remote_avatar> remote_avatars;
    std::map<std::uint64_t, remote_shot> remote_shots;
    // Shots playing on whose balls are spares now (game/loose_shots.h), offline too.
    std::vector<remote_shot> loose_shots;
    std::optional<game_notice> notice;
    std::vector<world_word> world_words;

    // nullopt: in my pocket. Not saved: leaving the course puts it away.
    std::optional<my_ball> ball;
    // My other balls, at rest where I put them (game/my_balls.h): offline only,
    // and not saved; the hub's bus clears them. Online they are the server's rows
    // (online_view::spare_balls). `balls_placed` numbers them and their ages.
    std::vector<spare_ball> spare_balls;
    std::int64_t balls_placed = 0;
    std::optional<shot_playback> shot;  // while my ball moves
    std::optional<relief_selection> relief;
    player_state player;
    // Whether I take my cart round (where the course has carts): chosen
    // before a course starts; else I carry my bag.
    bool takes_cart = true;
    cart_state cart;
    std::optional<cart_ride> ride;  // sat in a cart, or stepping into or out of one
    std::optional<::door_push> door_push;  // walking into a seat's door
    // Carts going over onto a side and lying there, as shown, by owner (0:
    // mine): presentation, from when each was seen tipping.
    std::map<std::uint64_t, cart_fall_shown> cart_falls;
    // Online, riding in another's cart: their cart as their ride_motion
    // rows carry it (game/ride_sync.h).
    std::optional<ride_view> ride_shown;
    std::optional<cart_righting> righting;  // standing a tipped cart back up
    look_state look;
    watch_state watch;
    watch_state compass;  // my compass held up, on the watch's timeline
    // What I smoke and drink while I use it; offline, the timed effects of
    // what I used (online the server's: online_view::effects).
    std::optional<item_use_shown> smoking;
    std::optional<item_use_shown> drinking;
    std::vector<active_effect> effects;
    game_mode mode = game_mode::walking;
    std::size_t selected_club = 0;  // the club in hand
    std::vector<std::string> carried_clubs;
    bag_place bag;  // not saved: it stays where it is from hole to hole
    std::optional<bag_look> bag_view;  // looking into my bag (game/bag_view.h)
    std::optional<bag_handling> handling;  // my bag or club being handled
    // My favourite colour (a setting, game/settings.h), which app sets
    // every frame: my bag's and cart's paint (game/gear_paint.h).
    std::uint8_t favourite_colour = 0;
    // The height setting, centimetres (game/body_shape.h); the standard golfer until set.
    std::optional<int> height_cm;
    std::uint8_t tracer_colour = 0;  // likewise a setting: my flight line's colour
    address_state address;
    // The setup I last stepped away from or swung, at its ball: stepping up
    // to that ball again with that club starts from its face, ball position
    // and backswing (the aim is where I face). A club swap forgets it.
    std::optional<shot_setup> kept_setup;
    // Which side of the ball I stand (a setting, game/settings.h), which
    // app sets every frame.
    handedness hand = handedness::right;
    // Offline, shot number n of the round rolls round_shot_seed(round_seed,
    // n) (game/shot_dice.h); a course starting picks the round's seed.
    std::uint64_t round_seed = 0;
    int shots_hit = 0;
    // Online: my player_bag row as last taken in, and the bag move or club
    // I sent that it has yet to show (game/bag_sync.h).
    std::optional<room_bag> bag_row_seen;
    std::optional<bag_expectation> bag_expected;
    // Online: the hand, natural shape and favourite colour last sent to my
    // player row (set_golfer), so a change is sent once.
    std::optional<golfer_row> golfer_sent;

    // Online: my part in the cart radios shared in my room (game/shared_radio.h).
    shared_radio_sync radio_share;
    // This machine's UTC clock in milliseconds, which app sets every frame.
    std::int64_t local_unix_ms = 0;
    // The weather over the course now (course_weather_at in
    // game/mode_dispatch.h), refreshed every update. Offline the god menu
    // (core/god_menu.h) may hold one in its place.
    weather_state weather;
    std::optional<weather_state> weather_override;

    // Hold-to-view overlays, refreshed every update.
    bool rangefinder_active = false;
    float rangefinder_zoom = 0.0f;  // 0 at the eye .. 1 fully zoomed (game/rangefinder.h)
    rangefinder_reading rangefinder;
    float rangefinder_locked_seconds = 0.0f;  // on the flag this long
    std::uint32_t rangefinder_ping = 0;       // its readings so far, each its own roll of the weather's
    float rangefinder_ping_left = 0.0f;       // until its next
    bool course_map_active = false;
    course_map_view course_map_view;
    bool scorecard_active = false;
    // Pacing a distance off, and the count shown (game/pacing.h).
    std::optional<pacing_walk> pacing;
    std::optional<::pace_count> pace_count;
    // Crouched reading the green, 0 standing .. 1 down, and how long I have
    // been down: the green's dots' clock (game/green_read.h).
    float crouch = 0.0f;
    float green_read_seconds = 0.0f;

    // Meters travelled that have not earned movement XP yet.
    float walk_meters_pending = 0.0f;
    float cart_meters_pending = 0.0f;
    // Offline: the round being played in the save's history (save_data::rounds),
    // once it has a hole; a new round starts none.
    std::optional<std::size_t> history_round;
    // Offline: metres walked and driven not yet a whole metre of statistics, by statistic.
    std::map<std::string, float> statistic_meters_pending;

    std::vector<xp_drop> xp_drops;
    std::optional<shot_number_popup> shot_number;
    // XP gains too small to show yet, per skill (see xp_drop_tuning).
    std::map<std::string, std::int64_t> pending_xp_drop_amounts;
    flight_line my_flight_line;
    std::vector<audio_event> audio_events;
    // Where lightning struck a golfer (mine offline, the room's online), for
    // the sky to draw: app takes them every frame (core/lightning_frame.h).
    std::vector<glm::vec3> strike_points;
    // Offline lightning (game/lightning_play.h): the session's dice, picked
    // from the clock at the first check, and the last check number rolled.
    std::uint64_t lightning_seed = 0;
    std::int64_t lightning_checked = 0;

    // Render caches outside game_state key on this; it only ever increases.
    std::uint64_t terrain_render_revision = 0;
    static_anchor_cache static_anchors;
};

// A state with `content` copied in and no course yet; start one with
// start_course (game/course_session.h).
game_state make_game_state(const game_content& content, const save_data& save);

// One frame. Online the world always plays on (shots, item uses, bag and
// cart handling, rides, others, the server's answers, my motion); a hub
// screen, a ball preparation the server has yet to answer and my results
// only limit what `input` may begin. Offline those hold it still, and online
// travel or a room not yet ready freezes it until the complete snapshot.
void update_game(game_state& state, const game_input& input, float dt, frame_profile* profile = nullptr);

void update_xp_drops(game_state& state, float dt);
void update_shot_number(game_state& state, float dt);

// Where I look, walking or in a cart: my yaw, turned by my head in a cart.
float view_yaw(const game_state& state);

// A course has been started (start_course).
bool course_started(const game_state& state);
// My ball is on a hole and not yet in its cup.
bool ball_in_play(const game_state& state);
bool shot_playing(const game_state& state);
// My ball's hole's course for simulate_shot. Borrows from `state`; needs a ball.
shot_course current_shot_course(const game_state& state);

// Follows `result` from the ball's position until it has played.
void play_shot(game_state& state, shot_result result);
// Walking on foot with something interact would act on in reach
// (game/interactables.h).
bool interact_available(const game_state& state);
bool cart_on_road(const game_state& state);

// Static anchors: see static_anchor_cache.
static_anchor_cache build_static_anchor_cache(const game_state& state, frame_profile* profile = nullptr);
bool static_anchor_cache_is_current(const game_state& state);
void refresh_static_anchor_cache(game_state& state, frame_profile* profile = nullptr);
void mark_terrain_render_dirty(game_state& state);
// A replacement state restarts terrain_render_revision, but render caches
// outside game_state key on it. Call this so the revision keeps increasing.
void continue_terrain_render_revision(game_state& state, std::uint64_t previous_revision);
// Hole `hole`'s tee and pin on the ground.
glm::vec3 tee_anchor_position(const game_state& state, std::size_t hole);
glm::vec3 pin_anchor_position(const game_state& state, std::size_t hole);
// How tall the flagstick of `static_anchors.pins[pin]` stands: its cup's own, else the scale's.
float pin_height_meters(const game_state& state, std::size_t pin);
