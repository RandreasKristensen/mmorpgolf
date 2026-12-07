#include "game/remote_players.h"

#include "game/address_play.h"
#include "game/course_session.h"
#include "game/ball_contact.h"
#include "game/mode_dispatch.h"
#include "game/play_area.h"
#include "game/player_jump.h"
#include "game/shot_simulation.h"
#include "game/swing.h"
#include "game/world_sounds.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <limits>
#include <utility>

#include <glm/geometric.hpp>

namespace {
bool connected(const game_state& state) {
    return state.online.status == net_status::connected;
}

void follow(game_state& state, remote_avatar& avatar, const std::uint64_t account, const room_player& player, const bool known,
            const float dt) {
    const net_tuning& tuning = state.tuning.net;
    const net_motion& motion = *player.motion;
    const float since = state.online.server_now != 0
        ? std::clamp(server_seconds_between(player.motion_at, state.online.server_now), 0.0f, tuning.remote_extrapolation_seconds)
        : 0.0f;
    glm::vec3 target = extrapolate_motion(motion, since);
    float yaw = wrap_angle(motion.yaw + motion.turn_rate * since);
    // Riding along: in the seat of the cart as it is shown. Driving the
    // cart I ride in: at its wheel as its ride motions carry it.
    const std::optional<std::uint64_t> ridden = motion.mode == motion_mode::ride ? cart_ridden_by(state, account) : std::nullopt;
    const bool carrying_me = motion.mode == motion_mode::cart && state.ride_shown && state.ride_shown->owner == account;
    const std::optional<cart_pose> cart = ridden ? shown_cart(state, *ridden) : std::nullopt;
    if (cart) {
        target = seat_position(*cart, cart_seat::passenger, state.tuning.cart);
        yaw = cart->yaw;
    } else if (carrying_me) {
        target = seat_position(state.ride_shown->shown, cart_seat::driver, state.tuning.cart);
        yaw = state.ride_shown->shown.yaw;
    }
    const float surface = terrain_height(state.area, target);
    target.y = surface;
    // A motion sent from the air: they hopped. Half the height, as the ground
    // sampled again may differ by a hair.
    const player_tuning& player_moves = state.tuning.player;
    const bool on_foot = motion.mode == motion_mode::walk || motion.mode == motion_mode::idle;
    const bool hopping = (!known || avatar.motion_at != player.motion_at) && on_foot &&
        motion.position.y - terrain_height(state.area, motion.position) > 0.5f * airborne_height;

    if (!known) {
        avatar.position = target;
        avatar.motion_at = player.motion_at;
    } else if (avatar.motion_at != player.motion_at) {
        // Stepping into or out of a cart blends over the step.
        const bool steps = in_cart(avatar.mode) != in_cart(motion.mode);
        avatar.correction = avatar.position - target;
        // On foot their height is their own up and down.
        if (on_foot) {
            avatar.correction.y = 0.0f;
        }
        avatar.correction_seconds = steps ? state.tuning.cart.step_seconds : tuning.remote_correction_seconds;
        avatar.correction_left = avatar.correction_seconds;
        avatar.motion_at = player.motion_at;
    }
    avatar.correction_left = std::max(0.0f, avatar.correction_left - dt);
    const float blend = avatar.correction_seconds > 0.0f ? avatar.correction_left / avatar.correction_seconds : 0.0f;
    const float shown_y = known ? avatar.position.y : surface;
    avatar.position = target + avatar.correction * blend;
    if (on_foot) {
        const vertical_body taking_off = hopping ? hopped(avatar.vertical, player_moves) : avatar.vertical;
        avatar.vertical = settle_on_foot(taking_off, shown_y, terrain_height(state.area, avatar.position), player_moves, dt);
        avatar.position.y = avatar.vertical.y;
    } else {
        avatar.vertical = vertical_body{};
    }
    avatar.yaw = yaw;
    avatar.mode = motion.mode;
    const float crouch_seconds = state.tuning.green_read.crouch_seconds;
    const float crouch_change = crouch_seconds > 0.0f ? dt / crouch_seconds : 1.0f;
    avatar.crouch = clamp01(avatar.crouch + (on_foot && motion.crouched ? crouch_change : -crouch_change));
    tick_item_use(avatar.smoking, state.items, dt);
    tick_item_use(avatar.drinking, state.items, dt);
}

// Their bag or clubs handled as their bag row says, from its start: a row
// arriving late resumes it part way, and choosing among carried clubs is no
// handling at all.
void follow_bag(game_state& state, remote_avatar& avatar, const room_bag& bag, const float dt) {
    if (avatar.handling) {
        avatar.handling = handling_after(*avatar.handling, state.tuning.player, dt);
    }
    if (bag.handling && (!avatar.bag_seen || avatar.bag_seen->handled_at != bag.handled_at) && state.online.server_now != 0) {
        avatar.handling = handling_since(*bag.handling, bag.handled_at, state.online.server_now, state.tuning.player);
    }
    avatar.bag_seen = bag;
}

// What they smoke and drink, from their item_in_use rows' starts: a use
// begun before I saw them resumes part way and silently.
void follow_item_uses(game_state& state, const std::uint64_t account, remote_avatar& avatar) {
    if (state.online.server_now == 0) {
        return;
    }
    for (const auto& [id, use] : state.online.item_uses) {
        const item_definition* item = state.items.find(use.item_id);
        if (use.account_id != account || item == nullptr || !item->use) {
            continue;
        }
        const bool smokes = item->kind == item_kind::smokable;
        std::optional<item_use_shown>& playing = smokes ? avatar.smoking : avatar.drinking;
        std::int64_t& shown_at = smokes ? avatar.smoked_at : avatar.drank_at;
        const float since = std::max(0.0f, server_seconds_between(use.used_at, state.online.server_now));
        if (use.used_at <= shown_at || since >= item->use->seconds_per_use) {
            continue;
        }
        shown_at = use.used_at;
        playing = item_use_shown{item->id, since, use.used_at};
        if (use.used_at >= avatar.seen_from) {
            push_item_use(state, *item, avatar.position);
        }
    }
}

// The swing of their club in `setup`: theirs, else the full swing's.
swing_tempo remote_tempo(const game_state& state, const shot_setup& setup) {
    const club_definition* club = find_club(state.clubs, setup.club_id);
    const swing_tuning& swing = state.tuning.swing;
    return club != nullptr ? swing_tempo_for(*club, swing)
                           : swing_tempo{swing.backswing_seconds, swing.downswing_seconds, swing.follow_seconds,
                                         swing.finish_hold_seconds, swing.finish_share};
}

}

void update_remote_players(game_state& state, const float dt) {
    if (!is_online(state) || !connected(state)) {
        return;  // frozen until the server is back
    }
    for (const auto& [account, player] : state.online.players) {
        if (account == state.online.account_id || !player.motion) {
            continue;
        }
        const bool known = state.remote_avatars.count(account) != 0;
        remote_avatar& avatar = state.remote_avatars[account];
        if (!known) {
            avatar.seen_from = state.online.server_now;
        }
        follow(state, avatar, account, player, known, dt);
        follow_item_uses(state, account, avatar);
        if (const auto bag = state.online.bags.find(account); bag != state.online.bags.end()) {
            follow_bag(state, avatar, bag->second, dt);
        }
    }
    for (auto it = state.remote_avatars.begin(); it != state.remote_avatars.end();) {
        const auto player = state.online.players.find(it->first);
        const bool gone = player == state.online.players.end() || !player->second.motion || it->first == state.online.account_id;
        it = gone ? state.remote_avatars.erase(it) : std::next(it);
    }

    for (auto it = state.remote_shots.begin(); it != state.remote_shots.end();) {
        remote_shot& shot = it->second;
        const bool resting = shot.elapsed >= shot.result.duration;
        const bool struck = shot.elapsed >= 0.0f;
        shot.elapsed += dt;
        shot.blend.elapsed += dt;
        if (!struck && shot.elapsed >= 0.0f) {
            if (const club_definition* club = find_club(state.clubs, shot.input.club_id)) {
                push_club_hit(state, *club, shot.result, shot.input.ball_start);
            }
        }
        shot.next_event = push_shot_events(state, shot.result, shot.correction, shot.next_event, shot.elapsed);
        if (shot.result.holed && !resting && shot.elapsed >= shot.result.duration) {
            push_audio_event(state, audio_event_type::ball_cup, remote_shot_position(shot));
        }
        extend_flight_line(shot.trail, remote_shot_position(shot), state.tuning.flight_path);
        shot.trail.rested_seconds = std::max(0.0f, shot.elapsed - shot.result.duration);
        it = flight_line_faded(shot.trail, state.tuning.flight_path) ? state.remote_shots.erase(it) : std::next(it);
    }
}

shot_course room_shot_course(const game_state& state, const room_shot& shot) {
    std::vector<bool> flags_in(state.area.cups.size(), true);
    for (const int out : shot.flags_out) {
        if (out >= 0 && static_cast<std::size_t>(out) < flags_in.size()) {
            flags_in[static_cast<std::size_t>(out)] = false;
        }
    }
    shot_course course = make_shot_course(state.area, static_cast<std::size_t>(std::max(0, shot.hole)),
                                                course_weather_at(state, shot.record.setup.shot_at), state.place, flags_in,
                                                state.tuning);
    course.practice = !state.place.rules.scored;
    return course;
}

shot_result room_shot_result(const game_state& state, const room_shot& shot, const std::vector<flight_contact>& contacts) {
    const shot_course course = room_shot_course(state, shot);
    if (contacts.empty()) {
        return simulate_struck_shot(shot.record, shot.golfer, course, state.tuning, state.clubs);
    }
    return replay_contacts(shot.record, shot.golfer, course, state.tuning, state.clubs, contacts).result;
}

namespace {
// The shot as it plays after `contact` (a ball_contact_event row) joined its
// contacts: the result rebuilt, the sounds already heard not repeated, and
// the ball blending from where it was drawn.
template <typename Playing>
void meet_contact(const game_state& state, Playing& playing, const room_contact& met, const glm::vec3& drawn) {
    if (!playing.source || met.index != static_cast<int>(playing.contacts.size())) {
        return;
    }
    playing.contacts.push_back(met.contact);
    playing.watch.predicted.reset();  // the row's contact replaces my own prediction
    playing.result = room_shot_result(state, *playing.source, playing.contacts);
    playing.correction = glm::vec3(0.0f);
    const float at = std::clamp(playing.elapsed, 0.0f, playing.result.duration);
    playing.blend = contact_blend{drawn - shot_position_at(playing.result, at), 0.0f, state.tuning.net.shot_correction_seconds};
    playing.next_event = static_cast<std::size_t>(std::count_if(
        playing.result.events.begin(), playing.result.events.end(),
        [&playing](const shot_event& event) { return event.time <= playing.elapsed; }));
}
}

bool meet_room_contact(game_state& state, const room_contact& met) {
    const bool mine = met.account_id == state.online.account_id;
    const auto matches = [&met](const auto& playing) {
        return playing.source && playing.source->stroke == met.stroke && playing.source->hole == met.hole;
    };
    if (mine) {
        if (state.shot && matches(*state.shot)) {
            meet_contact(state, *state.shot, met, state.ball ? state.ball->position : glm::vec3(0.0f));
            return true;
        }
        return false;
    }
    const auto shot = state.remote_shots.find(met.account_id);
    if (shot == state.remote_shots.end() || !matches(shot->second)) {
        return false;
    }
    meet_contact(state, shot->second, met, remote_shot_position(shot->second));
    return true;
}

void start_remote_shot(game_state& state, const room_shot& shot) {
    // Their game sent where they stood just before the shot (launch_shot), so
    // the motion I have is the one it was hit from.
    const auto avatar = state.remote_avatars.find(shot.account_id);
    const auto player = state.online.players.find(shot.account_id);
    if (avatar != state.remote_avatars.end() && player != state.online.players.end()) {
        avatar->second.hit_swing_started_at = player->second.motion ? player->second.motion->swing_started_at : 0;
    }
    const bool valid_hole = !state.place.rules.scored ? shot.hole == -1
        : shot.hole >= 0 && static_cast<std::size_t>(shot.hole) < state.holes.size();
    if (!valid_hole) {
        return;
    }
    const shot_setup& setup = shot.record.setup;
    remote_shot playing;
    playing.input = setup;
    playing.source = shot;
    playing.result = room_shot_result(state, shot);
    playing.correction = shot.rest - playing.result.rest_position;
    playing.elapsed = -remote_tempo(state, setup).down_seconds;
    extend_flight_line(playing.trail, remote_shot_position(playing), state.tuning.flight_path);
    state.remote_shots[shot.account_id] = std::move(playing);
}

std::optional<remote_address> remote_address_pose(const game_state& state, const std::uint64_t account) {
    const auto avatar = state.remote_avatars.find(account);
    const auto player = state.online.players.find(account);
    const auto ball = state.online.balls.find(account);
    if (avatar == state.remote_avatars.end() || player == state.online.players.end() || ball == state.online.balls.end() ||
        !player->second.motion) {
        return std::nullopt;
    }
    const net_motion& motion = *player->second.motion;
    const bool struck_motion = avatar->second.hit_swing_started_at != 0 &&
        motion.swing_started_at == avatar->second.hit_swing_started_at;
    // At impact the owner sends idle while watching the ball. That heartbeat
    // must not erase the finish, but walking away or a fresh address must.
    if (struck_motion || motion.mode == motion_mode::idle) {
        // Struck: the club comes down as the shot has it, through the ball to
        // the finish, held a while.
        const auto shot = state.remote_shots.find(account);
        if (shot != state.remote_shots.end()) {
            const shot_setup& setup = shot->second.input;
            const swing_tempo tempo = remote_tempo(state, setup);
            const club_definition* club = find_club(state.clubs, setup.club_id);
            const bool at_stance = club != nullptr && horizontal_distance(motion.position,
                stance_at_address(state.area, setup, club->spec, golfer_scale_of(state, account), state.tuning).position)
                <= state.tuning.net.motion_correction_distance;
            if (shot->second.elapsed < tempo.follow_seconds + tempo.hold_seconds && (struck_motion || at_stance)) {
                return remote_address{setup, swing_club_raise(swing_impact_seconds(tempo) + shot->second.elapsed, setup.backswing, tempo)};
            }
        }
        if (struck_motion) { return std::nullopt; }
    }
    if (!at_ball(motion.mode)) {
        return std::nullopt;
    }
    shot_setup stood;
    stood.ball_start = ball->second.position;
    if (const auto bag = state.online.bags.find(account); bag != state.online.bags.end()) {
        stood.club_id = bag->second.club_in_hand;
    }
    stood.hand = player->second.hand;
    remote_address address{with_sent_setup(stood, motion.setup), 0.0f};
    if (motion.mode == motion_mode::swing) {
        const float since = state.online.server_now != 0
            ? std::max(0.0f, server_seconds_between(motion.swing_started_at, state.online.server_now))
            : 0.0f;
        address.club_raise = swing_meter_at(since, address.setup.backswing, state.tuning.swing);
    }
    return address;
}

glm::vec3 remote_shot_position(const remote_shot& shot) {
    const float duration = shot.result.duration;
    const float progress = duration > 0.0f ? std::clamp(shot.elapsed / duration, 0.0f, 1.0f) : 1.0f;
    return shot_position_at(shot.result, std::clamp(shot.elapsed, 0.0f, duration)) + shot.correction * progress +
        blend_offset(shot.blend);
}

bool remote_shot_playing(const remote_shot& shot) {
    return shot.elapsed < shot.result.duration;
}

std::vector<shown_ball> remote_balls(const game_state& state) {
    std::vector<shown_ball> balls;
    for (const auto& [account, shot] : state.remote_shots) {
        if (remote_shot_playing(shot)) {
            balls.push_back(shown_ball{account, remote_shot_position(shot)});
        }
    }
    for (const auto& [account, ball] : state.online.balls) {
        const auto shot = state.remote_shots.find(account);
        const bool playing = shot != state.remote_shots.end() && remote_shot_playing(shot->second);
        if (account != state.online.account_id && !playing) {
            const bool holed = ball.in_cup && ball.hole >= 0;
            balls.push_back(
                shown_ball{account, holed ? lying_in_cup(state, static_cast<std::size_t>(ball.hole), ball.position) : ball.position});
        }
    }
    // Everyone's spares at rest, mine too: the rows are the only truth online.
    for (const auto& [id, spare] : state.online.spare_balls) {
        balls.push_back(shown_ball{spare.account, spare.position});
    }
    return balls;
}

player_relationship relationship_to(const game_state& state, const room_player& player) {
    const room_player* me = my_room_player(state);
    if (me != nullptr && me->group_id != 0 && player.group_id == me->group_id) {
        return player_relationship::grouped;
    }
    return player_relationship::unknown;
}

std::optional<std::uint64_t> nearest_player(const game_state& state, const float distance) {
    std::optional<std::uint64_t> best;
    float best_distance = std::numeric_limits<float>::max();
    for (const auto& [account, avatar] : state.remote_avatars) {
        if (state.online.players.find(account) == state.online.players.end()) {
            continue;
        }
        const float apart = horizontal_distance(avatar.position, state.player.position);
        if (apart <= distance && apart < best_distance) {
            best = account;
            best_distance = apart;
        }
    }
    return best;
}
