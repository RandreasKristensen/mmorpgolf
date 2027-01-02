#pragma once

// Gameplay feel constants, loaded from assets/play/tuning/ by
// game/tuning_loader.h. Every field is required in the file; the zero
// defaults here only exist so the structs are plain values. Distances are in
// meters, times in seconds, angles in radians unless named otherwise.

#include "physics/cart_fall.h"
#include "physics/cup.h"
#include "physics/impact.h"
#include "physics/physics_tuning.h"
#include "physics/turf_contact.h"
#include "physics/land_relief.h"
#include "physics/terrain.h"
#include "game/tree_season.h"
#include "game/watch_state.h"
#include "game/seat_look.h"
#include "game/club_carry_rules.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

struct world_scale_tuning {
    float meters_per_world_unit = 0.0f;
    float ball_physics_radius_meters = 0.0f;
    // The ball as drawn: bigger than the real one so it reads at the
    // picture's lines, yet small enough to drop into the cup as drawn
    // (cup_tuning: the cup is drawn as big as it plays).
    float ball_visual_radius_meters = 0.0f;
    float pin_visual_height_meters = 0.0f;
    // The short flags of a practice green (the hub's cups).
    float practice_pin_visual_height_meters = 0.0f;
    // What a player or cart bumps into at a standing flagstick.
    float flagstick_radius_meters = 0.0f;
};

struct terrain_build_tuning {
    int min_sections = 0;           // terrain_spline::sample_count
    float ground_cell_size = 0.0f;  // spacing of the ground grid, the one surface of a play area
    // How far from a hole's edge the ground takes to ease into the course's land.
    float ground_blend_distance = 0.0f;
    terrain_zone_tuning zones;      // bunker and water carve depths
    land_relief relief;             // the land's and greens' relief, before the ground is built on it
    float fairway_cell_size = 0.0f;  // the ground's spacing over fairways and greens, on land
    float zone_cell_size = 0.0f;     // the ground's spacing over bunkers and ponds
};

struct ball_tuning {
    float stop_speed = 0.0f;  // below this (and grounded) the ball is at rest
    // A ball lost in water lies on the pond's floor this long before it goes
    // back to where it was hit from.
    float water_linger_seconds = 0.0f;
    float water_restitution = 0.0f;
    float water_friction = 0.0f;  // per 1/60 s of contact, see physics/collision.h
    float settle_speed = 0.0f;    // normal speed below which a grounded ball rolls instead of bouncing
};

// One surface as the ball meets it (physics/turf_contact.h), dry, and the
// share of its stimp, contact angle (soft ground gives more), restitution,
// friction and plugging speed it has soaked (blended by the weather's wetness).
struct surface_tuning {
    turf dry;
    float wet_stimp_scale = 0.0f;
    float wet_contact_angle_scale = 0.0f;
    float wet_restitution_scale = 0.0f;
    float wet_friction_scale = 0.0f;
    float wet_plug_speed_scale = 0.0f;
};

// A surface under a cart's wheels (physics/cart_dynamics.h): its rolling
// resistance and the tyres' grip, dry, and the share of each it has soaked.
struct cart_surface_tuning {
    float rolling_resistance = 0.0f;
    float grip = 0.0f;
    float wet_rolling_resistance_scale = 0.0f;
    float wet_grip_scale = 0.0f;
    bool digs_in = false;  // soft ground: a sliding cart's wheels dig in and trip it
};

// Under a cart: a cart road (a path), else the ground's material.
struct cart_surfaces_tuning {
    cart_surface_tuning path;
    cart_surface_tuning fairway;
    cart_surface_tuning rough;
    cart_surface_tuning heavy_rough;
    cart_surface_tuning green;
    cart_surface_tuning bunker;
    cart_surface_tuning water;
};

// Every surface but water (which the ball sinks into), from surfaces.json,
// and what each is to a cart.
// A green's stimp is its course's (course_definition), not the surface's.
struct surfaces_tuning {
    surface_tuning fairway;
    surface_tuning rough;
    surface_tuning heavy_rough;
    surface_tuning green;
    surface_tuning bunker;
    cart_surfaces_tuning cart;
};

// The cups, one on every green (physics/cup.h): the real hole's size
// scaled by `leniency` (cup_leniency, the one named departure from the real
// cup), drawn as big as it plays; the flagstick's real thickness, and a
// ball resting in another green's cup dropped wrong_cup_drop_distance from
// its centre.
struct cup_tuning {
    float radius_meters = 0.0f;
    float depth_meters = 0.0f;
    float leniency = 0.0f;
    float rim_radius_meters = 0.0f;
    cup_contact_tuning contact;
    float flagstick_radius_meters = 0.0f;
    float wrong_cup_drop_distance_meters = 0.0f;
};

// A piecewise-linear curve through (x, y) points in rising x, held past
// either end.
struct tuning_curve {
    std::vector<glm::vec2> points;

    float at(const float x) const {
        if (points.empty()) {
            return 0.0f;
        }
        if (x <= points.front().x) {
            return points.front().y;
        }
        for (std::size_t i = 1; i < points.size(); ++i) {
            if (x <= points[i].x) {
                const glm::vec2 a = points[i - 1];
                const glm::vec2 b = points[i];
                return a.y + (b.y - a.y) * (x - a.x) / (b.x - a.x);
            }
        }
        return points.back().y;
    }
};

struct swing_tuning {
    // The swing's tempo (game/swing.h), whatever its length: back to the
    // top, down to impact, then through to the finish, held a while. A
    // putter's stroke has its own, its through-stroke the backswing mirrored.
    float backswing_seconds = 0.0f;
    float downswing_seconds = 0.0f;
    float follow_seconds = 0.0f;
    float putt_backswing_seconds = 0.0f;
    float putt_downswing_seconds = 0.0f;
    float putt_follow_seconds = 0.0f;
    // How far a full swing goes through, as a share of the full finish (the
    // club over the head) by backswing: a chip's is short, a three-quarter
    // swing's and longer go all the way, as real swings do.
    tuning_curve finish_by_backswing;
    // The swipe's meter (game/swing.h): seconds to a full backswing, and
    // the strike's timing, on time this near the top and as mistimed as it
    // gets this much further off.
    float meter_full_seconds = 0.0f;
    float timing_window_seconds = 0.0f;
    float timing_full_seconds = 0.0f;
    // The club's speed share by backswing (0 none .. 1 full .. past 1
    // overswing): a full swing's clock (tests/fixtures/reference/impact.json),
    // and a putter's pendulum.
    tuning_curve speed_share;
    tuning_curve putting_speed_share;
    // A ball one unit back in the stance (ball_position -1): degrees of loft
    // the shaft's lean takes off, and degrees steeper the club comes down.
    float ball_position_loft_degrees = 0.0f;
    float ball_position_attack_degrees = 0.0f;
    // A strike at least this near the face's middle sounds pure; below it,
    // the club's mishit sound.
    float pure_strike_centredness = 0.0f;
};

// Setting a shot up over the ball (game/shot_setup.h): one step of each
// dial, how a held key repeats them, and how far the stance moves.
struct setup_tuning {
    float aim_step_degrees = 0.0f;
    float face_step_degrees = 0.0f;
    float ball_position_step = 0.0f;
    // One step of the backswing dial: backswing_step_short at the shortest
    // backswing, growing with the backswing to backswing_step_full at full,
    // so a chip's steps are as fine for its length as a full swing's are.
    float backswing_step_short = 0.0f;
    float backswing_step_full = 0.0f;
    float putter_backswing_step_short = 0.0f;
    float putter_backswing_step_full = 0.0f;
    float overswing_max = 0.0f;  // the longest backswing, past full (not a putter's)
    // Metres the stance moves along the aim for one unit of ball position.
    float ball_position_meters = 0.0f;
    float repeat_delay_seconds = 0.0f;
    float repeat_rate = 0.0f;          // steps per second
    float repeat_acceleration = 0.0f;  // steps per second, per second
    float max_repeat_rate = 0.0f;
    // The right button held moving further than this (mouse counts) is a
    // drag; less, it is a click (core/key_bindings.h).
    int drag_threshold_counts = 0;
    // Looking down at the ball, a left-drag this far (mouse counts) is one
    // step of the face (up and down) or the ball (left and right).
    int pull_counts_per_step = 0;
    // A whole swipe (game/swing.h): a right-drag this far across (mouse
    // counts), or the touchpad's two fingers scrolling this far across.
    int swipe_drag_counts = 0;
    float swipe_wheel_amount = 0.0f;
    // A touchpad holds the right button this long after two fingers stop, and
    // where it frees the cursor, this long after it last pointed; a gesture
    // keeps to the axis it has gone furthest along once it has gone this far
    // (scroll units) (core/touchpad_drag.h).
    float touchpad_grace_seconds = 0.0f;
    float touchpad_cursor_grace_seconds = 0.0f;
    float touchpad_axis_lock_amount = 0.0f;
    // The open course map (game/course_map_view.h): zoomed in at most this
    // many times, by this factor a wheel notch and a touchpad's scroll unit;
    // an arrow held slides it so many half papers a second.
    float map_zoom_most = 0.0f;
    float map_zoom_per_notch = 0.0f;
    float map_zoom_per_travel = 0.0f;
    float map_pan_per_second = 0.0f;
};

// Looking into my bag (game/bag_view.h): how long the view takes to ease to
// it and the highlighted club to lift, how far it lifts (world units), the
// height above the bag's foot my head turns to before the bag is drawn, and
// the framed view the eyes ease to: this many metres out from the mouth on
// its strap side and above it, looking down into it.
struct bag_view_tuning {
    float ease_seconds = 0.0f;
    float lift_seconds = 0.0f;
    float lift = 0.0f;
    float look_height = 0.0f;
    float frame_back_meters = 0.0f;
    float frame_above_meters = 0.0f;
};

// Standing to the ball at my height (game/address_view.h address_posture):
// one set of clubs fits the standard golfer, so a taller one's hands hold
// the club higher (hand_height_share of the height difference), the shaft
// more upright and the stance closer, and they bend bend_per_meter_degrees
// more per metre taller, within the bend limits; a shorter one the other way,
// and holds it out from them by short_reach_share of the difference.
struct address_posture_tuning {
    float hand_height_share = 0.0f;
    float short_reach_share = 0.0f;
    float bend_per_meter_degrees = 0.0f;
    float min_bend_degrees = 0.0f;
    float max_bend_degrees = 0.0f;
};

// Bunny hopping, a named owner departure from real golf (game/movement_step.h
// hop_chain): a hop within landing_window_seconds of landing, after an air
// time strafing (A or D held while turning the same way) through
// strafe_turn_radians, adds gain (world units/s) to my speed, up to ceiling,
// just above a cart's top speed in the game.
struct bunny_hop_tuning {
    float landing_window_seconds = 0.0f;
    float gain = 0.0f;
    float ceiling = 0.0f;
    float strafe_turn_radians = 0.0f;
};

struct player_tuning {
    watch_tuning watch;
    compass_tuning compass;
    bunny_hop_tuning bunny_hop;
    club_carry_tuning club_carry;
    bag_view_tuning bag_view;
    address_posture_tuning address_posture;
    float walk_speed = 0.0f;
    float run_factor = 0.0f;  // Shift held: walking speed times this
    float turn_rate = 0.0f;
    // Looking around, first person: the arrow keys look up and down at
    // look_pitch_rate (rad/s) as far as max_look_pitch (rad) either way; the
    // mouse turns mouse_look_radians per count at 100% mouse sensitivity.
    float look_pitch_rate = 0.0f;
    float max_look_pitch = 0.0f;
    float mouse_look_radians = 0.0f;
    float ball_interact_radius = 0.0f;
    // F held this long picks up my nearest resting ball; a shorter press is a tap.
    float ball_pickup_hold_seconds = 0.0f;
    // How near F held takes a flag out of or back into its cup, or picks up a
    // lying one (game/green_flags.h).
    float flag_reach = 0.0f;
    // How far behind a ball the player stands teeing it up.
    float ball_stand_off_distance = 0.0f;
    // My bag: in reach on foot this far from it, set down this far to my
    // side (game/golf_bag.h).
    float bag_reach = 0.0f;
    float bag_set_down_distance = 0.0f;
    // Handling my bag takes this long, while walking on: setting it down,
    // taking it up, onto or off a cart (game/bag_handling.h); swapping the
    // club in hand for one from it, club_swap_seconds.
    float bag_handle_seconds = 0.0f;
    float club_swap_seconds = 0.0f;
    // A hop on foot (game/player_jump.h): up at jump_speed (world units/s),
    // pulled down at jump_gravity (world units/s^2).
    float jump_speed = 0.0f;
    float jump_gravity = 0.0f;
    // On foot I bump into what stands on the ground (game/body_contact.h)
    // as a circle this wide round my feet, and step up onto a walkable top
    // up to step_up over them, about a stair.
    float body_radius = 0.0f;
    float step_up = 0.0f;
};

// The golf cart (game/golf_cart.h), in world units and seconds: where it
// sits and parks, its body and how it sounds. How it drives is its item's
// spec (physics/cart_dynamics.h) on the surfaces' cart numbers.
struct cart_tuning {
    float steering_wheel_rate = 0.0f;  // how quickly the driver turns the wheel to where A or D hold it (1/s)
    // A named departure from real: a cart's whole physics runs this many
    // times faster than real time, so it takes a real cart's paths (its
    // climbs, slides and tips the same) at this many times its speed, and
    // beats walking as a cart does on a real course (game_top_speed).
    float time_scale = 0.0f;
    // Its seats, each this far to the side of its middle: the driver's on
    // the left, the passenger's on the right, and the rear seats behind them
    // rear_seat_behind further back (game/cart_seats.h).
    float seat_offset = 0.0f;
    float rear_seat_behind = 0.0f;
    // The cart round whoever sits in it (game/seated_body.h), over the ground
    // as its model is built: a sat-on cushion's top, the floor and rear
    // footrest, the roof's underside; and how far ahead of the seat's middle feet go.
    float seat_height_meters = 0.0f;
    float floor_height_meters = 0.0f;
    float roof_underside_meters = 0.0f;
    float footwell_meters = 0.0f;
    float board_reach = 0.0f;        // to a seat, as far as the server lets one step into it; from its middle, to right it
    // A seat's door: beside the cart's side at the seat, out to door_depth
    // from the side and door_half_length along it either way of the seat.
    // Walking into the cart there (my walk within door_push_share, a
    // cosine, of straight in) for door_push_seconds steps into a seat; the
    // other seat's owner scoots across it over scoot_seconds more.
    float door_depth = 0.0f;
    float door_half_length = 0.0f;
    float door_push_share = 0.0f;
    float door_push_seconds = 0.0f;
    float scoot_seconds = 0.0f;
    // At the wheel, my right hand takes this long to let go of it for the
    // radio while I point (game_input::pointing), and as long to take it back.
    float hand_off_wheel_seconds = 0.0f;
    // Looking back from either seat (game/seat_look.h), shown only.
    seat_look_tuning look_back;
    // A cart going over falls as a rigid box onto the ground (physics/cart_fall.h):
    // `fall.friction` is the sliding friction of its body on the ground (dry
    // grass against plastic and steel panels, 0.4 to 0.6: one number for every
    // surface, a modelling choice).
    cart_fall_tuning fall;
    // Standing a tipped cart up (cart_righting.h): a golfer of at least this
    // Strength level does it alone; below it takes two (a named departure from
    // the full skills plan, docs/todo/skills.md section 13). It turns back
    // upright over right_turn_seconds, shown only.
    int lone_right_strength_level = 0;
    // Pushing a cart, mostly out of sand (game/cart_push.h), by the same holders as
    // standing one up (owner): the force they push with along its heading,
    // up to push_speed_mps. A named departure: two real golfers push less
    // than a cart up a bunker's side takes; the requirement, not the force, is the rule.
    float push_force_n = 0.0f;
    float push_speed_mps = 0.0f;
    // Pushing is from its front or back end only: within push_reach of that
    // end's middle (body_front or body_back from its seats, facing it).
    float push_reach = 0.0f;
    // F held this long braces against it; a shorter press is a tap.
    float push_hold_seconds = 0.0f;
    // Where its sand bottle stands in its holder on its nose (game/care_rules.h), in its
    // frame (x left, y up, z forward, from the ground under its seat): the
    // foot of the bottle. The model's part tagged sand_bottle_holder is there.
    glm::vec3 sand_bottle_at{0.0f};
    float right_turn_seconds = 0.0f;
    float bag_behind_seat = 0.0f;    // a bag strapped behind a seat, this far back from it
    float step_out_distance = 0.0f;  // from a seat, out to the side, where stepping out stands
    float step_seconds = 0.0f;       // stepping in or out
    // Where a course's carts are parked: beside hole 1's start, this far down
    // the hole and to its right, side by side park_spacing apart.
    float park_ahead_distance = 0.0f;
    float park_side_distance = 0.0f;
    float park_spacing = 0.0f;
    // A road counts as under the cart within half its width plus this margin
    // (and never less than min_road_reach).
    float road_reach_margin = 0.0f;
    float min_road_reach = 0.0f;
    // Its body is a rectangle body_half_width either side of its seats'
    // middle, from body_back behind it to body_front ahead (golf_cart.h
    // cart_solid): it bumps into what stands on the ground, people on foot
    // and other carts, and others into it (game/body_contact.h). It drives
    // up onto a walkable top up to step_up over its wheels, about a kerb.
    // Crashing, it bounces back by the restitution of what
    // it hit (the solids' tuning), heard from crash_sound_speed (m/s into it).
    float body_half_width = 0.0f;
    float body_front = 0.0f;
    float body_back = 0.0f;
    float step_up = 0.0f;
    float crash_sound_speed = 0.0f;
    // Pressed against something, of its motion along it, the share it loses
    // (0 slides along freely, 1 sticks).
    float scrape_friction = 0.0f;
    // The motor's loop plays at motor_idle_pitch, rising to
    // motor_top_speed_pitch at top speed and by motor_load_pitch more at
    // the motor's full force.
    float motor_idle_pitch = 0.0f;
    float motor_top_speed_pitch = 0.0f;
    float motor_load_pitch = 0.0f;
};

// Camera rigs. "back" is against the aim direction, "side" is to the
// stance's side of the ball. The field of view is the player's setting
// (game/settings.h), not tuning.
struct camera_tuning {
    float walking_eye_height = 0.0f;
    float walking_look_distance = 0.0f;
    // At address my eyes are my bent figure's (game/address_view.h).
    // The head turns from facing the ball (yaw 0, positive towards the
    // target) within the look's limits; the target and down views are two
    // framed looks in them, which R turns between in address_snap_seconds.

    float address_target_yaw_degrees = 0.0f;
    float address_target_pitch_degrees = 0.0f;
    float address_down_yaw_degrees = 0.0f;
    float address_down_pitch_degrees = 0.0f;
    float address_min_yaw_degrees = 0.0f;
    float address_max_yaw_degrees = 0.0f;
    float address_min_pitch_degrees = 0.0f;
    float address_max_pitch_degrees = 0.0f;
    float address_snap_seconds = 0.0f;
    float transition_seconds = 0.0f;        // blend time on rig changes and teleports
    float transition_jump_distance = 0.0f;  // eye movement per frame that counts as a teleport
    // What is held before my eyes (my emote props) is drawn at this field
    // of view, the one it was posed for, whatever the player's setting.
    float viewmodel_fov_degrees = 0.0f;
};

// What shows where a shot will go at address (game/address_play.h
// preview_shot): a full shot's flight for `start_line_share` of its carry
// (at least `start_line_min_meters`, so a chip shows a line), a point every
// step_seconds of it; the line's length tells the player about how far the
// shot goes (owner decision). For a putt only a line on the green this long
// from the ball along where it starts, no break (reading the green is the
// player's), its points this far apart so it lies on the slope.
struct shot_preview_tuning {
    float step_seconds = 0.0f;
    float start_line_share = 0.0f;
    float start_line_min_meters = 0.0f;
    float putt_line_meters = 0.0f;
    float putt_line_step_meters = 0.0f;
};

// The trail drawn behind a ball in flight.
struct flight_path_tuning {
    // Mine is the tracer_colour setting's (game/settings.h); others' the first.
    std::vector<glm::vec3> colors;
    float alpha = 0.0f;
    float min_point_spacing = 0.0f;
    int max_points = 0;
    float width_share = 0.0f;  // of the picture's height
    float fade_seconds = 0.0f;  // once the ball rests
};

// The rangefinder held up walking or in a cart (game/rangefinder.h).
struct rangefinder_tuning {
    float magnification = 0.0f;   // the zoom; the look turns this much slower
    float raise_seconds = 0.0f;   // from the eye to fully zoomed
    // It reads nothing nearer than min_range_meters, flags no further than
    // flag_range_meters and anything else no further than max_range_meters.
    float min_range_meters = 0.0f;
    float flag_range_meters = 0.0f;
    float max_range_meters = 0.0f;
    float march_step_meters = 0.0f;  // the view ray is marched in these, then bisected
    int refine_steps = 0;
    float flag_lock_degrees = 0.0f;  // the reticle this near the flagstick reads the flag
    // On locking onto the flag its ring flashes this many times over jolt_seconds.
    float jolt_seconds = 0.0f;
    int jolt_flashes = 0;
    // Round the eyepiece the view is unmagnified, darkened and greyed:
    // its brightness and saturation, 0 .. 1.
    float surround_brightness = 0.0f;
    float surround_saturation = 0.0f;
    // How tall people and carts stand to its laser, in world units.
    float person_height = 0.0f;
    float cart_height = 0.0f;
    // A new reading every ping_seconds. In weather (rangefinder_reach,
    // weathered_reading): its reach in full fog and in full rain, the
    // shares of pings their droplets return, and how far off at most.
    float ping_seconds = 0.0f;
    float fog_reach_meters = 0.0f;
    float rain_reach_meters = 0.0f;
    float fog_false_share = 0.0f;
    float rain_false_share = 0.0f;
    float false_return_meters = 0.0f;
};

// The "+25 XP" popups.
struct xp_drop_tuning {
    float lifetime_seconds = 0.0f;
    int min_visible_xp = 0;  // smaller gains are pooled until they reach this
};

// The number a struck shot pops up as (game/shot_number.h): a crit within
// crit_share of its planned carry. It pops up `fall` (overlay clip units)
// over the ball and falls onto it over lifetime_seconds, fading over its
// last fade_share. Its box is half_height high (clip units) at no distance,
// long_half_height at long_meters and beyond, a crit's crit_size times
// that; start_size times as it pops up, shrinking evenly to end_size times
// by the end of its life.
struct shot_number_tuning {
    float crit_share = 0.0f;
    float lifetime_seconds = 0.0f;
    float fall = 0.0f;
    float fade_share = 0.0f;
    float half_height = 0.0f;
    float long_half_height = 0.0f;
    float long_meters = 0.0f;
    float crit_size = 0.0f;
    float start_size = 0.0f;
    float end_size = 0.0f;
};

// Pacing a distance off on foot (game/pacing.h): a pace is pace_meters of
// level ground; its count pops up popup_ahead_meters ahead of my eyes and
// popup_drop_meters under them, as a shot's number does (shot_numbers).
struct pacing_tuning {
    float walk_factor = 0.0f;  // fraction of item-modified walking speed
    float pace_meters = 0.0f;
    float popup_ahead_meters = 0.0f;
    float popup_drop_meters = 0.0f;
};

// Crouched reading a green (game/green_read.h): my eye drops to eye_height
// (world units over my feet) over crouch_seconds. Its dots lie every
// spacing_meters within radius_meters, fading over the last edge_fade_meters
// and kept clear_meters off the cup and the ball; a dot slides drift_meters
// downhill at drift_speed_per_percent m/s per percent of slope, and stays
// put under level_percent.
struct green_read_tuning {
    float walk_factor = 0.0f;  // fraction of item-modified walking speed
    float eye_height = 0.0f;
    float crouch_seconds = 0.0f;
    float spacing_meters = 0.0f;
    float radius_meters = 0.0f;
    float edge_fade_meters = 0.0f;
    float clear_meters = 0.0f;
    float drift_meters = 0.0f;
    float drift_speed_per_percent = 0.0f;
    float level_percent = 0.0f;
};

// Limits on online motion updates (game/motion_sync.h).
struct net_tuning {
    float cart_reconcile_distance = 0.0f;
    float cart_reconcile_yaw = 0.0f;
    float max_unacked_seconds = 0.0f;
    float motion_heartbeat_seconds = 0.0f;     // resend at least this often while moving
    float motion_min_interval_seconds = 0.0f;  // never send motion more often than this
    float motion_correction_distance = 0.0f;   // resend when others' extrapolation is this far off (world units)
    float motion_correction_yaw = 0.0f;        // ...or turned this far off (radians)
    // Sat in a cart, looking round in steps this big (radians) is a new
    // motion, so others see me look back (game/seat_look.h).
    float seated_gaze_send_radians = 0.0f;
    // Within contact_send_meters of a ball in flight, movement goes at least every
    // contact_send_interval_seconds, so the server finds a contact from my steps soon.
    // A contact my game predicts from my own steps is retracted when the server's
    // row has not come contact_prediction_hold_seconds after its time (the rewind
    // window and the row's way here).
    float contact_send_meters = 0.0f;
    float contact_send_interval_seconds = 0.0f;
    float contact_prediction_hold_seconds = 0.0f;
    // Others are carried on along their last motion for at most this long,
    // then stand still; a new motion blends in over remote_correction_seconds.
    float remote_extrapolation_seconds = 0.0f;
    float remote_correction_seconds = 0.0f;
    // A shot the server says rests further than this from where this client
    // played it (world units) blends there: by the end of playback, or over
    // shot_correction_seconds once it has ended.
    float shot_correction_distance = 0.0f;
    float shot_correction_seconds = 0.0f;
    float notice_seconds = 0.0f;             // how long a notice shows
    // The open tee book asks for its course's counts again after this long, and
    // gives up on a request unanswered for tee_book_list_timeout_seconds (the
    // times are listed from the clock regardless, only the counts wait).
    float tee_book_refresh_seconds = 0.0f;
    float tee_book_list_timeout_seconds = 0.0f;
    // Driving with riders, my cart goes to them alone (a ride_motion row
    // each, only that rider follows) this often, seconds; they ride on it
    // carried on between, a new one blending in over ride_correction_seconds.
    float ride_motion_interval_seconds = 0.0f;
    float ride_correction_seconds = 0.0f;
    // A shared cart radio (game/radio_share.h). Its controller sends the
    // song's state at once when it changes, its timeline every
    // radio_update_seconds and whenever its song is radio_drift_seconds off
    // what it sent, never twice within radio_min_update_seconds. A listener
    // is searched to the shared timeline when radio_drift_seconds off it,
    // at most once every radio_correction_seconds.
    float radio_update_seconds = 0.0f;
    float radio_min_update_seconds = 0.0f;
    float radio_drift_seconds = 0.0f;
    float radio_correction_seconds = 0.0f;
};

// How long each source's XP awards are kept, hours: past a source's keep its
// dedupe keys can no longer come again (progress_rollup.h).
struct xp_award_keeps {
    float shot = 0.0f;
    float movement = 0.0f;
    float item = 0.0f;
    float collectible = 0.0f;
    float dap = 0.0f;

    float shortest() const { return std::min({shot, movement, item, collectible, dap}); }
};

// What the online server allows (server/mmorpgolf_module). Slack covers a
// client's honest rounding and lag, not cheating.
struct server_tuning {
    int course_cache_mib = 0;
    float course_revision_check_seconds = 0.0f;
    float motion_cell_meters = 0.0f;  // visible motion: this spatial cell and its eight neighbours
    // Owner departure from real golf: tee-time groups hold five, rather than four.
    int group_capacity = 0;
    float group_tee_spacing_meters = 0.0f;
    int tee_interval_minutes = 0;
    int tee_expiry_minutes = 0;
    int bus_early_minutes = 0;
    // The bus's horn sounds this long before it leaves.
    float last_call_seconds = 0.0f;
    // How many departures the server lists for the hub's board.
    int departure_board_rows = 0;
    float bus_reach_meters = 0.0f;
    // The book lists times up to the end of the hub's in-game day this many days
    // after today (1: tomorrow), so a time reads as today's or tomorrow's (game/tee_times.h).
    int tee_book_days_ahead = 0;
    float warmup_distance_meters = 0.0f;
    float warmup_reach_meters = 0.0f;
    int name_min_length = 0;  // code points
    int name_max_length = 0;
    float link_code_minutes = 0.0f;  // how long a link code works
    int link_codes_per_hour = 0;     // per account
    int link_failures_per_hour = 0;  // wrong codes per login
    float support_code_hours = 0.0f;  // how long a support code works
    // How long records nobody plays by are kept (docs/privacy.md): the counts
    // behind the link limits (at least their hour), and when rounds started.
    float link_record_keep_hours = 0.0f;
    float tee_start_keep_days = 0.0f;
    // Movement is stepped from the client's inputs, at most
    // max_motion_gap_seconds of steps saved up (movement_rules.h). Shown
    // speeds are clamped to the mode's speed (walking or the fastest cart)
    // times motion_speed_scale; a driver's ride motion may lie that far in
    // the time since, plus motion_distance_slack (play_rules.h). Steps on
    // foot may start step_start_tolerance from where the server has the
    // player (put out of a seat where the client saw the cart).
    float motion_speed_scale = 0.0f;
    float motion_distance_slack = 0.0f;  // world units
    float max_motion_gap_seconds = 0.0f;
    float step_start_tolerance = 0.0f;  // world units
    // Movement XP is paid for at most this many metres an hour, on foot and
    // at the wheel on a road: a little over steady play, so no one farms it.
    float walk_xp_meters_per_hour = 0.0f;
    float cart_xp_meters_per_hour = 0.0f;
    // Metres walked and driven are written to the statistics once this many
    // whole metres wait, and when leaving a room.
    float distance_count_meters = 0.0f;
    int history_page_rounds = 0;  // rounds of history a page of my_round_history holds
    float interact_slack = 0.0f;      // world units past an interaction radius
    // How far from the server's clock a shot's time (shot_setup::shot_at)
    // may be, and still pick its weather.
    float shot_time_slack_seconds = 0.0f;
    // A shared radio's timeline is anchored at the controller's estimate of
    // the server's clock, accepted within this of it; positions past
    // radio_max_track_hours are refused.
    float radio_time_slack_seconds = 0.0f;
    float radio_max_track_hours = 0.0f;
    // How much earlier than the server's clock the client may use an item
    // again, or act once its ball rests (it times them by frames).
    float timing_slack_seconds = 0.0f;
    // How far back movement may still arrive and count: a ball's contact
    // with a mover settles this long after it, and a batch whose steps all
    // end earlier than this counts as standing (step_timeline.h, contact_settle.h).
    float contact_rewind_seconds = 0.0f;
    // XP awards keep their per-award detail their source's keep, then are summed
    // per golfer, skill and month by a job run every xp_rollup_interval_hours
    // (at most the shortest keep), at most xp_rollup_batch_awards per run
    // (progress_rollup.h).
    xp_award_keeps xp_award_keep_hours;
    float xp_rollup_interval_hours = 0.0f;
    int xp_rollup_batch_awards = 0;
};

// The sign at every hole's tee (game/hole_sign.h), in world units. It stands
// on the tee box at its right edge looking down the hole, its face looking
// across the tee, and its posts stop shots like tree trunks.
struct hole_sign_tuning {
    float edge_inset = 0.0f;      // the board's middle, inside the tee box's right edge
    float forward_offset = 0.0f;  // along the hole from the tee (negative: behind it)
    float look_ahead = 0.0f;  // the hole's direction at the tee: towards its line this far down
    float board_width = 0.0f;   // along the hole
    float board_height = 0.0f;
    float board_thickness = 0.0f;
    float board_lift = 0.0f;    // the board's bottom edge over the higher post's foot
    float post_radius = 0.0f;
};

// The signs pointing the way to the tees (game/way_sign.h), in world units:
// fingerpost boards on one post out of play.
struct way_sign_tuning {
    float path_reach = 0.0f;     // a path leads the way when it comes this near the pin and the next tee
    float green_offset = 0.0f;   // the sign behind a green: at least this far past its edge
    float behind_reach = 0.0f;   // and up to this much further out, until it stands out of play
    float behind_spread = 0.0f;  // degrees either side of straight behind it may turn to, failing that
    float tee_clearance = 0.0f;  // every sign at least this far from every tee box, out of the way of play from it
    float path_offset = 0.0f;    // a junction's sign: the post's foot past the path's edge
    // A board's lettering is one fixed size, so its length follows its label
    // (way_board_length), from the post's axis to the pointed end along the
    // way it points. The face is painted at face height 24 texels over
    // board_height, text at the way_sign_number style's scale: a digit takes
    // 5 font pixels of that scale and a space 4, so these are texels / that
    // density, and the label's text is boxed by 10 texels each side.
    float board_length = 0.0f;  // for a one-digit label
    float digit_length = 0.0f;  // each digit after the first
    float space_length = 0.0f;  // each space between numbers
    float board_height = 0.0f;
    float board_thickness = 0.0f;
    float board_gap = 0.0f;   // between stacked boards, one's bottom edge to the next's top
    float board_lift = 0.0f;  // the lowest board's bottom edge over the post's foot
    float post_radius = 0.0f;
};

// The course world's cart paths (game/cart_path.h), in world units: slabs
// `piece_length` long laid along each path, their tops `top_lift` over the
// highest ground across them. The ball rolls on them as on turf this fast
// (a stimpmeter reading in feet); it bounces off them by the `solids` tuning's `path`.
// Nothing a cart stops at stands within `clearance` of a path's edge, so a
// cart driving along its edge clears trees, poles and signs.
struct cart_path_tuning {
    float piece_length = 0.0f;
    float top_lift = 0.0f;
    float ball_stimp_feet = 0.0f;
    float clearance = 0.0f;
    // Its bridges (game/cart_bridge.h): the steepest they go, how far the ground
    // may lean across a path by a pond (rise over run) before it is bridged,
    // and their kerbs, in metres.
    float bridge_grade = 0.0f;
    float bridge_lean = 0.0f;
    float kerb_height = 0.0f;
    float kerb_width = 0.0f;
};

// The tee box at every hole's tee (game/tee_box.h), in world units.
struct tee_box_tuning {
    float mat_width = 0.0f;
    float mat_length = 0.0f;
    float mat_backing = 0.0f;
    float mat_pile = 0.0f;
    float width = 0.0f;   // across the hole
    float length = 0.0f;  // down the hole
    float sample_spacing = 0.0f;  // between the ground samples whose mean is its level
    float blend_distance = 0.0f;  // round it, the levelled ground back to the land
};

// Fences (course worlds): their poles stop shots like tree trunks, their nets
// catch them, giving back little of the speed.
struct fence_tuning {
    float pole_radius = 0.0f;
};

// The ball off a solid of one kind (physics/solid.h): of its speed into it,
// the share kept; of its speed along it, the share lost.
struct solid_contact_tuning {
    float restitution = 0.0f;
    float friction = 0.0f;
};

// Per kind of solid (game/area_solids.h), as the ball meets it; a cart
// crashing into one bounces back by its restitution too.
struct solids_tuning {
    solid_contact_tuning trunk;
    solid_contact_tuning leaves;
    solid_contact_tuning pole;
    solid_contact_tuning net;
    solid_contact_tuning board;
    solid_contact_tuning flagstick;
    solid_contact_tuning lamp;
    solid_contact_tuning path;  // a cart path's top
    solid_contact_tuning cart;
    solid_contact_tuning person;
    solid_contact_tuning ball;  // another's at rest
    // The one who hit a shot is in its way only this long after the hit:
    // the club does not strike its own golfer, a ricochet can.
    float self_hit_grace_seconds = 0.0f;
    // A canopy slows a ball by this share of its speed per metre through it
    // (exponentially) and turns it at random by up to this many degrees per
    // metre (from the shot's dice).
    float leaves_drag_per_meter = 0.0f;
    float leaves_scatter_degrees_per_meter = 0.0f;
    // A bush's tangle counts as this many metres of canopy for each metre
    // through it: a ball going in seldom comes out.
    float bush_density = 0.0f;
};

// The floodlight poles along every hole (game/floodlights.h), in world
// units: alternating sides down the fairway, one beside the tee, one each
// side of the green. Their poles stop shots like tree trunks.
struct floodlight_tuning {
    float spacing = 0.0f;           // the most between fairway poles, along the hole
    float tee_clearance = 0.0f;     // no fairway pole nearer the tee than this, along the hole
    float green_clearance = 0.0f;   // nor nearer the pin
    float fairway_offset = 0.0f;    // a fairway pole's foot, out past the fairway's edge
    float tee_offset = 0.0f;        // the tee pole's, out past the tee box's left edge
    float green_offset = 0.0f;      // a green pole's, out past the green's edge
    float pole_height = 0.0f;       // its lamp head's middle over its foot
    float pole_radius = 0.0f;
    float arm_length = 0.0f;        // the lamp head, out from the pole towards what it lights
    // The lamp head's box: across, up and along where it points.
    float head_width = 0.0f;
    float head_height = 0.0f;
    float head_depth = 0.0f;
    // From a canopy (past its lamp head's reach), a trunk, post, another pole
    // or a playing surface, past its radius.
    float obstacle_clearance = 0.0f;
    // No pole within this of any hole's line of play, from the front of its
    // tee box to its pin.
    float play_line_half_width = 0.0f;
    float nudge_step = 0.0f;        // a blocked spot is tried again this much further out or along
    int nudge_tries = 0;
};

// Where the sky's clock stands (game/sky_clock.h): the same for every
// player, so the sky is the same for everyone at the same moment. The clock
// counts game days, its fraction the time of day in UTC; the date is each
// course's own (course_sky), in `year`. Visual only.
struct sky_timeline {
    std::int64_t anchor_unix_ms = 0;  // the real time at which...
    double anchor_game_day = 0.0;     // ...the game clock read this
    double game_days_per_real_day = 0.0;  // 0: frozen at the anchor
    int year = 0;  // every course's date is in it
};

// The wind over a course (game/weather.h): its speed at the profile's
// reference height (10 m, where wind is measured) drifts on its own slow
// noise between calm_speed and max_speed, the storm adding up to
// storm_speed in heavy rain; its direction swings about the course's own
// prevailing one, by at most direction_swing sideways per unit along it
// (1 is 45 degrees). Speeds in m/s, times in game hours.
struct wind_tuning {
    wind_profile profile;
    float hours = 0.0f;  // between the speed noise's points
    float calm_speed = 0.0f;  // never less: there is always some wind
    float max_speed = 0.0f;
    float storm_speed = 0.0f;
    float direction_hours = 0.0f;
    float direction_swing = 0.0f;
};

// The weather over a course (game/weather.h), in game hours. The storm is
// the regime, a noise regime_hours apart weighing regime_weight, over
// passing storms (two octaves, `spell_hours` and `detail_hours` apart). It gathers
// clouds from cloud_start to full cover at cloud_full, running ahead of it
// by cloud_trend times how far it moved over rain_lag_hours. Rain follows the
// storm rain_lag_hours behind, from rain_start to its heaviest (1) at
// rain_full, thinned to sun_shower_keep of that under a clear sky; rain
// under less cover than sun_shower_cloud is a sun shower. Thunder grows
// from rain_lag_hours' storm at thunder_start to its most at thunder_full,
// under cloud. The air's damp, a noise fog_hours apart and the regime
// weighing fog_regime_weight, lays fog from fog_start to its thickest at
// fog_full, cleared by rain of fog_rain_clear and by wind from
// fog_calm_wind to fog_wind_clear m/s. light_rain, rain, heavy_rain,
// light_fog and fog are the god menu's presets, and an amount is called the
// one it is nearest. Wetness (0..1) rises in rain by wetting_per_hour at
// amount 1 and falls by drying_per_hour in full sun, less under cloud,
// summed over the last history_hours in steps of step_hours. The rest is
// what rain and wet ground do to a shot.
// The air's temperature through a day (game/weather.h temperature_at).
struct temperature_tuning {
    float coldest_hour = 0.0f;         // local time, 0..24
    float warmest_hour = 0.0f;
    float cloud_range_damping = 0.0f;  // share of the day's range an overcast sky takes away
    float rain_cooling_c = 0.0f;       // degrees the heaviest rain cools the air
    float noise_c = 0.0f;              // degrees the weather wanders either way
    float noise_hours = 0.0f;
};

// How the year moves the weather (game/weather.h), one number per month,
// between the middles of the months as the course's day of the year falls,
// over the weather the rest of weather_tuning makes, which is a Danish
// summer's: storm_bias raises the storm (more cloud and rain, Denmark's
// autumn and winter), fog_bias the air's damp, wind_scale the wind's speed,
// and thunder_scale how much of a storm's thunder there is (summer's
// convection). From DMI's 1991-2020 normals: rain days, sunshine hours,
// fog days, mean wind and thunder days by month.
struct weather_season_tuning {
    std::array<float, 12> storm_bias{};
    std::array<float, 12> fog_bias{};
    std::array<float, 12> wind_scale{};
    std::array<float, 12> thunder_scale{};
};

struct weather_tuning {
    float regime_hours = 0.0f;
    float regime_weight = 0.0f;
    float spell_hours = 0.0f;
    float detail_hours = 0.0f;
    float detail_weight = 0.0f;
    float cloud_start = 0.0f;
    float cloud_full = 0.0f;
    float cloud_trend = 0.0f;
    float rain_start = 0.0f;
    float rain_full = 0.0f;
    float rain_lag_hours = 0.0f;
    float sun_shower_keep = 0.0f;
    float sun_shower_cloud = 0.0f;
    float light_rain = 0.0f;
    float rain = 0.0f;
    float heavy_rain = 0.0f;
    float thunder_start = 0.0f;
    float thunder_full = 0.0f;
    float fog_hours = 0.0f;
    float fog_regime_weight = 0.0f;
    float fog_start = 0.0f;
    float fog_full = 0.0f;
    float fog_rain_clear = 0.0f;
    float fog_calm_wind = 0.0f;
    float fog_wind_clear = 0.0f;
    float light_fog = 0.0f;
    float fog = 0.0f;
    float wetting_per_hour = 0.0f;
    float drying_per_hour = 0.0f;
    float history_hours = 0.0f;
    float step_hours = 0.0f;
    temperature_tuning temperature;
    weather_season_tuning seasons;
};

// What the ball lies on when it is hit: a tee box, else the material under it.
enum class ball_lie : std::uint8_t {
    tee,
    fairway,
    rough,
    green,
    bunker,
    water,
    heavy_rough
};

// How what the ball lies on changes a strike (game/delivery.h).
struct lie_tuning {
    // Grass between the face and the ball: the share of the face's grip
    // rough leaves (a flier), and the share of what is left that a soaked
    // lie's water film takes.
    float rough_grip_share = 0.0f;
    float wet_grip_loss = 0.0f;
    // Long grass grabbing the hosel: the share of the club's speed it
    // takes, and degrees it closes the face per degree of the club's loft
    // at a full backswing.
    float rough_speed_loss = 0.0f;
    float rough_face_close_per_loft = 0.0f;
    // The same out of heavy rough, the long grass the mower leaves: more
    // grass between face and ball, more of it round the hosel.
    float heavy_rough_grip_share = 0.0f;
    float heavy_rough_speed_loss = 0.0f;
    float heavy_rough_face_close_per_loft = 0.0f;
    // A ball picked clean from sand, and one exploded out of it.
    float sand_grip_share = 0.0f;
    sand_cushion sand;
    // At address the hands hang over the toes, holding the club this far
    // below its butt (stance_ball_distance_meters); metres between the feet.
    float hands_below_butt_meters = 0.0f;
    float stance_width_meters = 0.0f;
    // A shoe's footprint, whose four corners average the ground under a foot.
    float foot_length_meters = 0.0f;
    float foot_width_meters = 0.0f;
    // How far a golfer digs the feet into bunker sand.
    float bunker_feet_dig_meters = 0.0f;
    // Owner departure from real golf: the golfer absorbs part of the slope
    // (posture, grip, stance), so the club takes `stance_tilt_share` of it,
    // and no one stands on a bank steeper than `max_stance_degrees`.
    float stance_tilt_share = 0.0f;
    float max_stance_degrees = 0.0f;
};

// What play leaves on the ground and what it does to later balls
// (game/ground_marks.h, game/shot_marks.h, docs/gameplay_rules.md "Course
// care"). Metres, real seconds; a `wet` number is the value at soaked ground,
// blended from the dry one by the weather's wetness.
struct marks_tuning {
    // How long each kind lies before it is gone.
    float divot_hole_seconds = 0.0f;
    float filled_divot_seconds = 0.0f;
    float pitch_mark_seconds = 0.0f;
    float green_tyre_seconds = 0.0f;  // owner departure: real turf takes days
    float tyre_seconds = 0.0f;        // off greens and bunkers, drawn only
    float footprint_seconds = 0.0f;
    float sand_crater_seconds = 0.0f;
    float turf_piece_seconds = 0.0f;
    // Under the heaviest rain sand marks last this share of their time.
    float rain_sand_life_share = 0.0f;
    // At most this many marks in a place (the oldest go first), and in a
    // shot's record the nearest this many within record_radius_meters.
    int place_max = 0;
    int record_max = 0;
    float record_radius_meters = 0.0f;

    // A divot is the clubhead's cut through turf, by a club of at least
    // divot_min_loft_degrees swung back at least divot_min_backswing. As wide
    // as divot_width_share of the head heel to toe (club_spec
    // head_length_meters). As deep as the strike digs: divot_depth_meters at
    // a full, on-time swing, less in rough, more on soaked ground, times
    // 1 + divot_timing_depth x the strike's timing (late is fat and deeper,
    // early thin and shallower), times 1 +- divot_size_spread by its dice;
    // shallower than divot_min_depth_meters takes none. As long as the head
    // runs below the ground coming down at its angle of attack (steeper is
    // shorter): depth / tan(attack, at least divot_min_attack_degrees) x
    // divot_length_share, the turf cutting short what the arc alone would.
    float divot_min_loft_degrees = 0.0f;
    float divot_min_backswing = 0.0f;
    float divot_width_share = 0.0f;
    float divot_depth_meters = 0.0f;
    float divot_min_depth_meters = 0.0f;
    float divot_timing_depth = 0.0f;
    float divot_min_attack_degrees = 0.0f;
    float divot_length_share = 0.0f;
    float divot_rough_scale = 0.0f;
    float divot_wet_scale = 0.0f;
    float divot_size_spread = 0.0f;
    // The chance the turf comes out in one piece, dry and soaked; in rough times this.
    float divot_whole_dry = 0.0f;
    float divot_whole_wet = 0.0f;
    float divot_whole_rough_scale = 0.0f;
    // How far ahead the piece lands, and up to how far off the path (degrees).
    float turf_throw_min_meters = 0.0f;
    float turf_throw_max_meters = 0.0f;
    float turf_throw_scatter_degrees = 0.0f;

    // A pitch mark: a landing on a green faster into it than pitch_speed_mps
    // (times pitch_wet_speed_scale soaked) dents it pitch_depth_per_mps per
    // m/s above that, at most pitch_max_depth_meters. Estimates: no published
    // threshold was found. A chip or low pitch (falling from under about 7 m)
    // leaves a dry green unmarked; a full iron (17 to 20 m/s down) dents it.
    float pitch_speed_mps = 0.0f;
    float pitch_wet_speed_scale = 0.0f;
    float pitch_depth_per_mps = 0.0f;
    float pitch_max_depth_meters = 0.0f;
    // Its radius grows with its depth from pitch_min_radius_meters to
    // pitch_radius_meters, and it runs longer the way the ball came, by up to
    // pitch_stretch of its width for the deepest.
    float pitch_min_radius_meters = 0.0f;
    float pitch_radius_meters = 0.0f;
    float pitch_stretch = 0.0f;

    // Sand: where a ball lands, and where a club explodes it out.
    float sand_landing_radius_meters = 0.0f;
    float sand_landing_depth_meters = 0.0f;
    float explosion_length_meters = 0.0f;
    float explosion_width_meters = 0.0f;
    float explosion_depth_meters = 0.0f;

    // Footprints in sand, one per stride.
    float footprint_length_meters = 0.0f;
    float footprint_width_meters = 0.0f;
    float footprint_depth_meters = 0.0f;
    float footprint_wet_depth_meters = 0.0f;
    float footprint_stride_meters = 0.0f;
    // A cart's rear tyres: ruts on greens and in sand, merged up to
    // rut_segment_meters, or less where the cart turns more than
    // rut_turn_degrees, so a rut follows a curve; tracks elsewhere only from
    // tracks_min_wetness, drawn only. A tyre sliding sideways faster than
    // rut_tear_slide_mps tears the turf rather than pressing it.
    float tyre_width_meters = 0.0f;
    float green_rut_depth_meters = 0.0f;
    float green_rut_wet_depth_meters = 0.0f;
    float sand_rut_depth_meters = 0.0f;
    float rut_slide_depth_scale = 0.0f;  // deeper by this per m/s of sideways slide
    float rut_segment_meters = 0.0f;
    float rut_turn_degrees = 0.0f;
    float rut_tear_slide_mps = 0.0f;
    float tracks_min_wetness = 0.0f;

    // What a mark does to a ball: a divot hole's club speed lost to the
    // ground; a filled divot's grip, as thin sand; in sand marks the
    // explosion's speed and spin scaled and plugging from slower landings;
    // on a green the roll's stimp scaled inside a mark.
    float divot_speed_loss = 0.0f;
    float filled_grip_share = 0.0f;
    float sand_mark_speed_scale = 0.0f;
    float sand_mark_spin_scale = 0.0f;
    float sand_mark_plug_scale = 0.0f;
    float green_mark_stimp_scale = 0.0f;

    // Caring for it: how long repairing a mark, putting a divot hole right and
    // a pass of the rake take, and how near a mark must be to act on it. The
    // rake smooths this far round where its golfer looks, up to rake_aim_meters
    // off, and is taken from further away than anything else (owner: raking is easy).
    float repair_seconds = 0.0f;
    float fill_seconds = 0.0f;
    float rake_seconds = 0.0f;
    float rake_take_seconds = 0.0f;  // bending down for a rake and up with it
    float rake_radius_meters = 0.0f;
    float rake_aim_meters = 0.0f;
    float rake_take_reach_meters = 0.0f;
    float care_reach_meters = 0.0f;
    // A rake lies this far outside each bunker's edge.
    float rake_off_edge_meters = 0.0f;
    float rake_spacing_meters = 0.0f;  // no rake starts nearer another
    // Rule 8.1a: putting the ground right improves my own lie within this
    // far of my ball (stance and swing) or along my line to the hole for
    // care_line_meters, care_line_half_width_meters either side.
    float care_stance_meters = 0.0f;
    float care_line_meters = 0.0f;
    float care_line_half_width_meters = 0.0f;
    // Owner departure from Rule 13.1c: tyre ruts on a green only fade.
    bool tyre_repairable = false;
};

// How widely a golfer's swing strays and how setups are told apart
// (game/shot_ability.h), designed at every skill 99.
struct golfer_tuning {
    // One deviation of each channel at the top level: the club's speed as
    // a share, the face and the path in degrees, the strike in metres.
    float speed_share_spread = 0.0f;
    float face_spread_degrees = 0.0f;
    float path_spread_degrees = 0.0f;
    float strike_toe_spread_meters = 0.0f;
    float strike_high_spread_meters = 0.0f;
    // Every spread times this at level 1, easing to 1 at the top level.
    float spread_at_level_one = 0.0f;
    // The face and strike spreads times this at the longest overswing.
    float overswing_spread = 0.0f;
    // A strike timed as badly as it gets (shot_setup::strike_timing): the
    // speed and strike-height spreads times mistimed_spread; too early,
    // struck this far lower on the face (thin); too late, this share of the
    // club's speed lost in the turf and struck this far higher (fat).
    float mistimed_spread = 0.0f;
    float early_strike_low_meters = 0.0f;
    float late_speed_loss = 0.0f;
    float late_strike_high_meters = 0.0f;
    // Playing the natural shape: the spreads times this; and how far the
    // stock face leans to it.
    float natural_shape_spread = 0.0f;
    float natural_face_bias_degrees = 0.0f;
    // A shape in full: the face this far open or closed to the path (a fade
    // or a draw), the ball this far back or forward of stock (a punch or
    // high), a wedge's face opened from start to full (a flop).
    float curve_full_degrees = 0.0f;
    float ball_full = 0.0f;
    float flop_start_degrees = 0.0f;
    float flop_full_degrees = 0.0f;
};

// Shared paired greeting: real metres and server-clock seconds.
struct dap_tuning {
    float reach_meters = 0.0f;
    float seconds = 0.0f;
    float offer_seconds = 0.0f;  // how long an unanswered offer stands
    // The timeline, as shares of `seconds`: the hand raised and drawn back
    // by windup_share, swung in faster and faster to slap the other's at
    // contact_share, curled round it by clasp_share, held until
    // release_share, then let go and fallen.
    float windup_share = 0.0f;
    float contact_share = 0.0f;
    float clasp_share = 0.0f;
    float release_share = 0.0f;
    float hand_height_meters = 0.0f;  // the palms meet this high, midway between the two
    // The wrist drawn back from the shoulder: out to its side, back and down.
    float windup_out_meters = 0.0f;
    float windup_back_meters = 0.0f;
    float windup_drop_meters = 0.0f;
    float elbow_bend_share = 0.0f;  // the raised elbow out of the shoulder-to-wrist line, of its length
    // The hand, larger than life like the figure's arm: the palm, the four
    // fingers as one band per joint, and the thumb.
    float palm_width_meters = 0.0f;
    float palm_length_meters = 0.0f;
    float palm_thickness_meters = 0.0f;
    float finger_width_meters = 0.0f;
    float finger_thickness_meters = 0.0f;
    float finger_base_meters = 0.0f;
    float finger_middle_meters = 0.0f;
    float finger_tip_meters = 0.0f;
    float thumb_thickness_meters = 0.0f;
    float thumb_base_meters = 0.0f;
    float thumb_middle_meters = 0.0f;
    float thumb_tip_meters = 0.0f;
    float grip_curl_degrees = 0.0f;  // each finger joint's bend round the other's hand
};

// What a ball that hits a person does to them (game/ball_hit_rules.h). The
// bands are shares of rangefinder.person_height; speeds are the ball's, in m/s.
struct ball_hit_tuning {
    float head_band_share = 0.0f;  // the top of the body: a contact above 1 - this is a head hit
    float legs_band_share = 0.0f;  // a contact below this is the legs
    // Slower than this a ball does nothing (a putt rolling into a foot).
    float min_speed_mps = 0.0f;
    // The speed share of a hit is 0 at putt_speed_mps and below, rising
    // linearly to 1 at drive_speed_mps and above.
    float putt_speed_mps = 0.0f;
    float drive_speed_mps = 0.0f;
    // The chance a head hit at a speed share of 1 knocks someone out.
    float head_knockout_max = 0.0f;
};

// A knocked-out golfer's body (game/fallen_body.h): how long it lies, and
// the size of the low box it is for a ball, a walker and a cart. Its length
// is a standing person's height (rangefinder.person_height).
struct knockout_tuning {
    float body_minutes = 0.0f;
    float body_half_width_meters = 0.0f;
    float body_height_meters = 0.0f;
};

// Lightning striking golfers (game/lightning_rules.h): at full thunder in the
// open a golfer is struck on average once per open_strike_hours; a check runs
// every check_seconds. The factors scale that chance by where the golfer is.
struct lightning_tuning {
    float check_seconds = 0.0f;
    float open_strike_hours = 0.0f;
    float building_factor = 0.0f;  // under a building's roof
    float tree_factor = 0.0f;      // under a tree's canopy
    float address_factor = 0.0f;   // club in hand at address or in the swing
    float knockout_share = 0.0f;   // of strikes that knock out, the rest daze
};

struct game_tuning {
    dap_tuning dap;
    world_scale_tuning scale;
    terrain_build_tuning terrain;
    physics_tuning physics;
    wind_tuning wind;
    weather_tuning weather;
    ball_tuning ball;
    surfaces_tuning surfaces;
    cup_tuning cup;
    swing_tuning swing;
    setup_tuning setup;
    player_tuning player;
    cart_tuning cart;
    camera_tuning camera;
    rangefinder_tuning rangefinder;
    shot_preview_tuning shot_preview;
    flight_path_tuning flight_path;
    xp_drop_tuning xp_drops;
    shot_number_tuning shot_numbers;
    pacing_tuning pacing;
    green_read_tuning green_read;
    net_tuning net;
    server_tuning server;
    hole_sign_tuning hole_sign;
    way_sign_tuning way_sign;
    cart_path_tuning cart_path;
    tee_box_tuning tee_box;
    fence_tuning fence;
    solids_tuning solids;
    tree_tuning trees;
    floodlight_tuning floodlights;
    sky_timeline sky_clock;
    lie_tuning lies;
    marks_tuning marks;
    golfer_tuning golfer;
    ball_hit_tuning ball_hits;
    knockout_tuning knockout;
    lightning_tuning lightning;
};
