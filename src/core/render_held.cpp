#include "core/render_held.h"

#include "core/render_turf.h"
#include "game/course_care.h"
#include "game/flag_play.h"
#include "game/golf_cart.h"
#include "game/play_area.h"
#include "physics/vector_math.h"
#include "renderer/bag_batch.h"
#include "renderer/figure_arms.h"
#include "renderer/figure_shape.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <array>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>

namespace {
// Every carried head's lowest point is this far over level ground.
constexpr float carried_head_clear_meters = 0.1f;
constexpr float carried_least_lean = carried_club_level_lean;  // no steeper, or the wrist would fold back
constexpr float club_grip_radius_meters = 0.016f;
constexpr float carried_most_lean = 1.48f;
constexpr int carried_lean_passes = 10;

// Down on my knees: how far bent, how far off what I work at I kneel, how
// near it my eyes come, and the shares of the time spent going down and up.
constexpr float kneel_stoop = 1.25f;
constexpr float kneel_off_meters = 0.55f;
constexpr float kneel_eye_off_meters = 0.28f;
constexpr float work_down_share = 0.22f;
constexpr float work_up_share = 0.18f;
constexpr float pat_meters = 0.09f;
constexpr float pats = 3.0f;
// Pouring sand: the hand over the hole, the bottle tipped, grains falling.
constexpr float pour_hand_meters = 0.3f;
constexpr float pour_tip = 2.3f;
constexpr int pour_grains = 10;
constexpr float grain_meters = 0.014f;
// Raking: the head goes this far either way of its middle, so often, the
// middle no nearer or further than this; the hand this far ahead and up.
constexpr float rake_stroke_meters = 0.35f;
constexpr float rake_strokes = 3.0f;
constexpr float rake_nearest_meters = 0.95f;
constexpr float rake_furthest_meters = 1.35f;
constexpr float rake_stoop = 0.3f;
constexpr float rake_hand_ahead = 0.24f;  // of the golfer's height, as is its height
constexpr float rake_hand_height = 0.52f;
constexpr float rake_look_pitch = -0.62f;

constexpr float bottle_meters = 0.28f;
constexpr float bottle_width_meters = 0.09f;
// A rake carried: level in the hand near its balance, its head ahead and a little lower.
constexpr float rake_grip_meters = 0.95f;  // from its head
constexpr float rake_carry_lean = 1.4f;
// Picking it up: bent down by this share of the time, then it comes up into the hand.
constexpr float take_stoop = 0.75f;
constexpr float take_crouch = 0.45f;
constexpr float take_down_share = 0.35f;
constexpr float take_hand_ahead = 0.3f;  // of the golfer's height, as is its height
constexpr float take_hand_height = 0.16f;
constexpr float rake_foot_meters = 0.04f;
constexpr float rake_handle_width_meters = 0.03f;
constexpr float flag_pole_radius_meters = 0.01f;
// Turf lies on the open palm, turned over within this share of the patting.
constexpr float turf_palm_grip = 0.2f;
constexpr float turf_turned_share = 0.25f;
constexpr float turf_fingers_in = 0.35f;  // across the body from straight ahead
// The sand bottle and turf are carried before me, the elbow bent: the wrist
// this far out, up and ahead (of the golfer's height).
const glm::vec3 before_me_wrist(0.17f, 0.57f, 0.16f);

float eased(const float t) {
    const float s = clamp01(t);
    return s * s * (3.0f - 2.0f * s);
}

// How far down at the work I am: 0 standing, 1 at it.
float work_depth(const care_work& work) {
    const float t = work.seconds / std::max(1.0e-3f, work.whole);
    return eased(t / work_down_share) * eased((1.0f - t) / work_up_share);
}

// How far through the part of the work done down there, 0 to 1.
float work_done(const care_work& work) {
    const float t = work.seconds / std::max(1.0e-3f, work.whole);
    return clamp01((t - work_down_share) / (1.0f - work_down_share - work_up_share));
}

bool taking_rake(const care_work& work) {
    return work.action.kind == care_action_kind::take_rake;
}

// How far down I am bent for the rake, and how far it has come up into my hand.
float take_bend(const care_work& work) {
    const float t = work.seconds / std::max(1.0e-3f, work.whole);
    return eased(t / take_down_share) * eased((1.0f - t) / (1.0f - take_down_share));
}
float take_lift(const care_work& work) {
    const float t = work.seconds / std::max(1.0e-3f, work.whole);
    return eased((t - 0.5f * take_down_share) / (1.0f - 0.5f * take_down_share));
}

bool raking(const care_work& work) {
    return work.action.kind == care_action_kind::rake_sand;
}

const care_work* shown_work(const game_state& game) {
    return game.care_work && on_foot(game) && game.mode == game_mode::walking ? &*game.care_work : nullptr;
}

std::size_t off_side(const render_remote_avatar& figure) {
    return figure.left_handed ? 1U : 0U;
}

// The way `figure`'s club hand's palm faces, hanging: in towards the body.
glm::vec3 club_palm(const render_remote_avatar& figure) {
    return yaw_left(yaw_direction(figure.yaw)) * (figure.left_handed ? -1.0f : 1.0f);
}

// A carried club's grip, its shaft running on to the head, past the thumb.
held_bar club_bar(const float yaw, const float lean, const float unit) {
    return held_bar{yaw_direction(yaw) * std::sin(lean) - world_up * std::cos(lean), club_grip_radius_meters / unit};
}

// Where the rake's head is on the sand, drawn to and fro.
glm::vec3 rake_head(const care_work& work, const game_state& game) {
    const float unit = game.tuning.scale.meters_per_world_unit;
    const glm::vec3 off = horizontal(work.at - game.player.position);
    const glm::vec3 ahead = safe_normalize(off, yaw_direction(game.player.yaw));
    const float middle = std::clamp(glm::length(off) * unit, rake_nearest_meters, rake_furthest_meters);
    const float along = middle + rake_stroke_meters * std::cos(glm::two_pi<float>() * rake_strokes * work.seconds / work.whole);
    const glm::vec3 at = game.player.position + ahead * (along / unit);
    return glm::vec3(at.x, sample_area(game.area, at).point.y, at.z);
}

render_turf_piece rod(const glm::vec3& from, const glm::vec3& to, const float width, const ground_box_paint paint) {
    render_turf_piece piece;
    piece.position = from;
    piece.length = width;
    piece.width = width;
    piece.thickness = glm::length(to - from);
    piece.tilt = tilt_from_up(to - from);
    piece.paint = paint;
    return piece;
}

// A rake with its head at `head`, its handle running `up` from it.
void add_rake(render_data& data, const glm::vec3& head, const glm::vec3& up, const float yaw, const float unit) {
    data.turf_pieces.push_back(rod(head, head + up * (rake_handle_meters / unit), rake_handle_width_meters / unit, ground_box_paint::rake));
    render_turf_piece bar;
    bar.position = head - world_up * (rake_foot_meters / unit);
    bar.yaw = yaw;
    bar.length = 0.05f / unit;
    bar.width = rake_head_meters / unit;
    bar.thickness = 0.05f / unit;
    bar.paint = ground_box_paint::rake;
    data.turf_pieces.push_back(bar);
}

// A carried rake: its head, and which way its handle runs from it.
struct held_rake {
    glm::vec3 head{0.0f};
    glm::vec3 up{0.0f};
};
held_rake carried_rake(const glm::vec3& hand, const float yaw, const float unit) {
    const glm::vec3 up = world_up * std::cos(rake_carry_lean) - yaw_direction(yaw) * std::sin(rake_carry_lean);
    return {hand - up * (rake_grip_meters / unit), up};
}

// The rake held at `hand`: carried, or drawn to and fro over the sand.
held_rake rake_in_hand(const game_state& game, const care_work* work, const glm::vec3& hand, const float yaw, const float unit) {
    const held_rake carried = carried_rake(hand, yaw, unit);
    if (work == nullptr || !raking(*work)) {
        return carried;
    }
    const glm::vec3 drawn = rake_head(*work, game) + world_up * (rake_foot_meters / unit);
    const glm::vec3 head = glm::mix(carried.head, drawn, work_depth(*work));
    return {head, safe_normalize(hand - head, world_up)};
}

// Whether the turf I hold is down in its hole.
bool turf_laid(const care_work* work) {
    return work != nullptr && work->action.kind == care_action_kind::replace_divot && work_done(*work) > 0.0f;
}

bool pouring(const care_work* work) {
    return work != nullptr && work->action.kind == care_action_kind::fill_divot;
}

// Which way the sand bottle stands in my hand: upright, tipped forward to pour.
glm::vec3 bottle_up(const care_work* work, const float yaw) {
    const float tip = pouring(work) ? pour_tip * work_depth(*work) : 0.0f;
    return world_up * std::cos(tip) + yaw_direction(yaw) * std::sin(tip);
}

// The rake I bend for, on its way from where it lies into `hand`.
void add_taken_rake(render_data& data, const game_state& game, const care_work& work, const glm::vec3& hand, const float yaw) {
    const auto lying = std::find_if(game.marks.rakes.begin(), game.marks.rakes.end(),
                                    [&work](const lying_rake& rake) { return rake.id == work.action.target; });
    if (lying == game.marks.rakes.end()) {
        return;
    }
    const float unit = game.tuning.scale.meters_per_world_unit;
    const float lift = take_lift(work);
    const glm::vec3 along = yaw_direction(lying->yaw);
    const glm::vec3 lying_grip = lying->position + along * ((0.5f * rake_handle_meters - rake_grip_meters) / unit);
    // Turned about the grip, its length kept: round on the level, then tipped.
    const float turned = lying->yaw + wrap_angle(yaw - lying->yaw) * lift;
    const float lean = glm::mix(glm::half_pi<float>(), rake_carry_lean, lift);
    const glm::vec3 up = world_up * std::cos(lean) - yaw_direction(turned) * std::sin(lean);
    add_rake(data, glm::mix(lying_grip, hand, lift) - up * (rake_grip_meters / unit), up, turned, unit);
}

void add_bottle(render_data& data, const glm::vec3& hand, const glm::vec3& up, const float unit) {
    data.turf_pieces.push_back(rod(hand - up * (0.5f * bottle_meters / unit), hand + up * (0.5f * bottle_meters / unit),
                                   bottle_width_meters / unit, ground_box_paint::sand_bottle));
}

// Sand from the tipped bottle's mouth to the hole.
void add_grains(render_data& data, const care_work& work, const glm::vec3& mouth, const float unit) {
    for (int i = 0; i < pour_grains; ++i) {
        const float phase = static_cast<float>(i) / static_cast<float>(pour_grains);
        const float fall = std::fmod(work.seconds * 3.0f + phase, 1.0f);
        const glm::vec3 scatter = yaw_direction(phase * 40.0f) * (0.05f * fall / unit);
        render_turf_piece grain;
        grain.position = glm::mix(mouth, work.at, glm::vec3(fall, fall * fall, fall)) + scatter;
        grain.length = grain.width = grain.thickness = grain_meters / unit;
        grain.paint = ground_box_paint::sand;
        data.turf_pieces.push_back(grain);
    }
}
}

float carried_club_clear_lean(const prop_model& club, const club_fit& fit, const float eye_height, const dap_hand_size& hand,
                              const float meters_per_world_unit) {
    render_remote_avatar standing;
    const glm::vec3 grip = club.point("grip");
    const auto clears = [&](const float lean) {
        standing.carried_club_hold =
            held_bar_offset(club_bar(standing.yaw, lean, meters_per_world_unit), club_palm(standing), !standing.left_handed, hand);
        const glm::mat4 frame = carried_club_frame(standing, eye_height, club, lean);
        return std::all_of(fit.head_corners.begin(), fit.head_corners.end(), [&](const glm::vec3& corner) {
            return (frame * glm::vec4(corner + grip, 1.0f)).y >= carried_head_clear_meters / meters_per_world_unit;
        });
    };
    float low = carried_least_lean;
    float high = carried_most_lean;
    if (clears(low)) {
        return low;
    }
    for (int pass = 0; pass < carried_lean_passes; ++pass) {
        const float middle = 0.5f * (low + high);
        (clears(middle) ? high : low) = middle;
    }
    return high;
}

void lean_carried_clubs(render_remote_avatar& figure, const game_state& game, const prop_catalog& props, cart_fit_memo& fits) {
    if (figure.swing || figure.seated) {
        return;
    }
    const float scale = club_head_scale(game.tuning.scale);
    const dap_hand_size hand = golfer_hand_size(game.tuning);
    const float unit = game.tuning.scale.meters_per_world_unit;
    const auto lean_of = [&](const std::string& model, const float loft) {
        const auto club = props.find(model);
        if (club == props.end()) {
            return carried_club_level_lean;
        }
        const auto key = std::make_pair(model, loft);
        auto fit = fits.club_heads.find(key);
        if (fit == fits.club_heads.end()) {
            fit = fits.club_heads.emplace(key, club_fit_of(club->second, loft, scale)).first;
        }
        return carried_club_clear_lean(club->second, fit->second, game.tuning.camera.walking_eye_height * figure.scale,
                                       hand, unit);
    };
    if (!figure.carried_club_model.empty()) {
        figure.carried_club_lean = lean_of(figure.carried_club_model, figure.carried_club_loft_degrees);
        const held_bar bar = club_bar(figure.yaw, figure.carried_club_lean, unit);
        const bool right = !figure.left_handed;
        figure.held_bars[right ? 1U : 0U] = bar;
        figure.carried_club_hold = held_bar_offset(bar, club_palm(figure), right, hand);
    }
    for (render_bag_club& spare : figure.carried_spares) {
        spare.lean = lean_of(spare.model, spare.loft_degrees);
    }
}

void pose_care_work(render_remote_avatar& me, const game_state& game) {
    const care_work* work = shown_work(game);
    const float unit = game.tuning.scale.meters_per_world_unit;
    const float h = game.tuning.camera.walking_eye_height * me.scale * figure_height_scale;
    // Turf laid in its hole leaves the hand empty, to hang again.
    const bool before_me = on_foot(game) && (game.care.holding == care_hold::sand_bottle ||
                                             (game.care.holding == care_hold::turf && !turf_laid(work)));
    const auto placed = [&me, h](const glm::vec3& local) {
        const glm::vec3 facing = yaw_direction(me.yaw);
        return me.position + (yaw_left(facing) * (me.left_handed ? -local.x : local.x) + world_up * (local.y - figure_crouch_drop * me.crouch) +
                              facing * local.z) * h;
    };
    if (work == nullptr) {
        if (before_me) {
            me.off_hand = placed(before_me_wrist);
        }
        return;
    }
    float depth = work_depth(*work);
    const glm::vec3 off = horizontal(work->at - me.position);
    const float distance = glm::length(off);
    const glm::vec3 ahead = safe_normalize(off, yaw_direction(me.yaw));
    me.yaw += wrap_angle(yaw_towards(glm::vec3(0.0f), ahead) - me.yaw) * depth;
    const glm::vec3 left = yaw_left(yaw_direction(me.yaw)) * (me.left_handed ? -1.0f : 1.0f);
    glm::vec3 wrist(0.0f);
    if (taking_rake(*work)) {
        depth = take_bend(*work);
        me.crouch = std::max(me.crouch, take_crouch * depth);
        me.stoop = take_stoop * depth;
        wrist = me.position + ahead * (take_hand_ahead * h) + left * (0.1f * h) + world_up * (take_hand_height * h);
    } else if (raking(*work)) {
        me.stoop = rake_stoop * depth;
        // The hand goes with the head, a little way.
        const glm::vec3 head = rake_head(*work, game);
        const float drawn = glm::length(horizontal(head - me.position)) * unit - rake_furthest_meters;
        wrist = me.position + ahead * (rake_hand_ahead * h + 0.3f * drawn / unit) + left * (0.1f * h) + world_up * (rake_hand_height * h);
    } else {
        me.crouch = std::max(me.crouch, depth);
        me.stoop = kneel_stoop * depth;
        // A step nearer where I stood too far off to reach it.
        const glm::vec3 kneeling = me.position + ahead * (std::max(0.0f, distance - kneel_off_meters / unit) * depth);
        me.position = glm::vec3(kneeling.x, terrain_height(game.area, kneeling), kneeling.z);
        const float beat = std::abs(std::sin(glm::pi<float>() * pats * work_done(*work)));
        const float over = pouring(work) ? pour_hand_meters + 0.03f * beat : 0.05f + pat_meters * beat;
        wrist = work->at + world_up * (over / unit);
    }
    // From where the hand is carried to the work and back.
    me.off_hand = glm::mix(placed(before_me ? before_me_wrist : figure_hanging_hand_at(me.stoop)), wrist, depth);
}

eye_pose care_eyes(const render_remote_avatar& me, const game_state& game, const glm::vec3& eye, const glm::vec3& target) {
    const care_work* work = shown_work(game);
    if (work == nullptr) {
        return {eye, target};
    }
    const float unit = game.tuning.scale.meters_per_world_unit;
    const float depth = work_depth(*work);
    const glm::vec3 look = target - eye;
    const glm::vec3 facing = safe_normalize(look, yaw_direction(me.yaw));
    const float yaw = yaw_towards(glm::vec3(0.0f), safe_normalize(horizontal(facing), yaw_direction(me.yaw)));
    const float pitch = std::asin(std::clamp(facing.y, -1.0f, 1.0f));
    const auto turned = [&look](const glm::vec3& from, const float to_yaw, const float to_pitch) {
        const glm::vec3 way = yaw_direction(to_yaw) * std::cos(to_pitch) + world_up * std::sin(to_pitch);
        return eye_pose{from, from + way * glm::length(look)};
    };
    if (raking(*work)) {
        return turned(eye, yaw, std::max(-steepest_view_radians, glm::mix(pitch, std::min(pitch, rake_look_pitch), depth)));
    }
    const float h = game.tuning.camera.walking_eye_height * me.scale * figure_height_scale;
    const glm::vec3 bent = (bent_at_hips(figure_eye, me.stoop) - glm::vec3(0.0f, figure_crouch_drop * me.crouch, 0.0f)) * h;
    if (taking_rake(*work)) {
        // Down and up with my head, still looking where I look.
        const glm::vec3 low = me.position + yaw_direction(me.yaw) * bent.z + world_up * bent.y;
        const glm::vec3 from = glm::mix(eye, low, take_bend(*work));
        return {from, from + look};
    }
    // Never over what I look at, or I would look down past my feet.
    const float room = std::max(0.0f, glm::length(horizontal(work->at - me.position)) - kneel_eye_off_meters / unit);
    const glm::vec3 low = me.position + yaw_direction(me.yaw) * std::min(bent.z, room) + world_up * bent.y;
    const glm::vec3 from = glm::mix(eye, low, depth);
    const glm::vec3 to_work = work->at - from;
    const float down = std::atan2(to_work.y, std::max(kneel_eye_off_meters / unit, glm::length(horizontal(to_work))));
    return turned(from, yaw + wrap_angle(me.yaw - yaw) * depth,
                  std::max(-steepest_view_radians, glm::mix(pitch, down, depth)));
}

void close_hands(render_data& data, const game_state& game) {
    const float unit = game.tuning.scale.meters_per_world_unit;
    const dap_hand_size size = golfer_hand_size(game.tuning);
    for (const flag_out& flag : game.flags_out) {
        if (!flag.carrier) {
            continue;
        }
        render_remote_avatar* figure = nullptr;
        if (*flag.carrier == my_flag_account(game)) {
            figure = data.my_figure ? &*data.my_figure : nullptr;
        } else {
            const auto other = std::find_if(data.remote_avatars.begin(), data.remote_avatars.end(),
                                            [&flag](const render_remote_avatar& avatar) { return avatar.player_id == *flag.carrier; });
            figure = other != data.remote_avatars.end() ? &*other : nullptr;
        }
        const std::optional<carried_flag> held = carried_flag_at(game, *flag.carrier, pin_height_meters(game, flag.hole));
        if (!held || held->upright) {
            continue;
        }
        glm::vec3 moved(0.0f);
        if (figure != nullptr && !figure->seated) {
            const std::size_t side = off_side(*figure);
            const held_bar bar{safe_normalize(held->tip - held->foot, yaw_direction(figure->yaw)), flag_pole_radius_meters / unit};
            const figure_arm arm =
                figure_arms(*figure, data.avatar_eye_height * figure->scale, data.ball_visual_radius_meters, false)[side];
            figure->held_bars[side] = bar;
            moved = arm.wrist + held_bar_offset(bar, arm.palm, side == 1U, size) - 0.5f * (held->foot + held->tip);
        }
        data.level_flags.emplace_back(held->foot + moved, held->tip + moved);
    }
    if (!data.my_figure || !on_foot(game)) {
        return;
    }
    render_remote_avatar& me = *data.my_figure;
    const care_work* work = shown_work(game);
    const std::size_t side = off_side(me);
    if (game.care.holding == care_hold::turf) {
        const glm::vec3 ahead = yaw_direction(me.yaw);
        const glm::vec3 inwards = yaw_left(ahead) * (side == 1U ? 1.0f : -1.0f);
        open_palm palm{safe_normalize(ahead + inwards * turf_fingers_in, ahead), world_up, turf_palm_grip, 1.0f};
        if (turf_laid(work)) {
            // Over, fingers still ahead, to pat it flat.
            const float turned = glm::pi<float>() * eased(work_done(*work) / turf_turned_share);
            palm.facing = world_up * std::cos(turned) + glm::cross(palm.fingers, world_up) * std::sin(turned);
            palm.share = work_depth(*work);
        }
        me.off_palm = palm;
    } else if (game.care.holding == care_hold::sand_bottle) {
        me.held_bars[side] = held_bar{bottle_up(work, me.yaw), 0.5f * bottle_width_meters / unit};
    } else if (game.care.holding == care_hold::rake || (work != nullptr && taking_rake(*work))) {
        const glm::vec3 wrist = figure_arms(me, data.avatar_eye_height * me.scale, data.ball_visual_radius_meters, false)[side].wrist;
        const held_rake held = rake_in_hand(game, work, wrist, me.yaw, unit);
        me.held_bars[side] = held_bar{-held.up, 0.5f * rake_handle_width_meters / unit};
    }
}

void add_held(render_data& data, const game_state& game) {
    const care_work* work = shown_work(game);
    const bool taking = work != nullptr && taking_rake(*work);
    if ((game.care.holding == care_hold::none && !taking) || !on_foot(game) || !data.my_figure) {
        return;
    }
    const render_remote_avatar& me = *data.my_figure;
    const float unit = game.tuning.scale.meters_per_world_unit;
    const std::size_t side = off_side(me);
    const figure_arm arm = figure_arms(me, data.avatar_eye_height * me.scale, data.ball_visual_radius_meters, false)[side];
    // On the open palm, or inside the closed fingers of what is held by its handle.
    const dap_hand_size size = golfer_hand_size(game.tuning);
    const glm::vec3 hand = me.held_bars[side]
        ? arm.wrist + held_bar_offset(*me.held_bars[side], arm.palm, side == 1U, size)
        : me.off_palm ? arm.wrist + me.off_palm->fingers * (0.5f * size.palm.y) + me.off_palm->facing * (0.5f * size.palm.z)
                      : arm.wrist;
    if (taking) {
        add_taken_rake(data, game, *work, hand, me.yaw);
        return;
    }
    switch (game.care.holding) {
    case care_hold::turf:
        for (const turf_piece& piece : game.marks.pieces) {
            if (piece.id != game.care.item) {
                continue;
            }
            // Back in its hole once down there, patted flat.
            data.turf_pieces.push_back(turf_box(game, piece, turf_laid(work) ? work->at : hand, me.yaw));
        }
        break;
    case care_hold::sand_bottle: {
        const glm::vec3 up = bottle_up(work, me.yaw);
        add_bottle(data, hand, up, unit);
        if (pouring(work) && work_done(*work) > 0.0f && work_done(*work) < 1.0f) {
            add_grains(data, *work, hand + up * (0.5f * bottle_meters / unit), unit);
        }
        break;
    }
    case care_hold::rake: {
        const held_rake held = rake_in_hand(game, work, hand, me.yaw, unit);
        add_rake(data, held.head, held.up, me.yaw, unit);
        break;
    }
    case care_hold::none:
        break;
    }
}
