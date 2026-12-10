#include "game/shot_playback.h"
#include "game/swing.h"
#include "game/game_state.h"
#include "game/course_session.h"
#include "game/flag_shots.h"
#include "game/mode_dispatch.h"
#include "game/text_ids.h"
#include "game/world_sounds.h"
#include "physics/vector_math.h"

#include <algorithm>

// Every way out of following a shot: I face what the shot camera was
// watching, so the walking view takes over looking at my ball (or where it
// was lost), never wherever I last faced.
void stop_following(game_state& state, const glm::vec3& watched) {
    state.mode = game_mode::walking;
    if (horizontal_distance(state.player.position, watched) > 0.0001f) {
        state.player.yaw = yaw_towards(state.player.position, watched);
    }
}

// Moves the ball along the playing shot; a holed shot completes the hole
// once it has finished playing.
void update_shot_playback(game_state& state, const float dt) {
    if (state.address.follow_elapsed) {
        const club_definition* club = find_club(state.clubs, state.address.setup.club_id);
        *state.address.follow_elapsed += dt;
        const bool still = (state.mode == game_mode::walking || state.mode == game_mode::following_shot) &&
            state.player.speed == 0.0f && state.player.turn_rate == 0.0f && !state.handling && !state.ride &&
            !state.bag_view && !state.watch.held;
        const swing_tempo tempo = club != nullptr ? swing_tempo_for(*club, state.tuning.swing) : swing_tempo{};
        if (!still || club == nullptr || *state.address.follow_elapsed >= tempo.follow_seconds + tempo.hold_seconds) {
            state.address.follow_elapsed.reset();
        }
    }
    if (!state.shot) {
        flight_line& line = state.my_flight_line;
        if (!line.points.empty()) {
            line.rested_seconds += dt;
            if (flight_line_faded(line, state.tuning.flight_path)) {
                line = flight_line{};
            }
        }
        return;
    }
    shot_playback& shot = *state.shot;
    shot.elapsed += dt;
    shot.blend.elapsed += dt;
    const float duration = shot.result.duration;
    const float progress = duration > 0.0f ? std::min(1.0f, shot.elapsed / duration) : 1.0f;
    my_ball& ball = *state.ball;
    ball.position = shot_position_at(shot.result, shot.elapsed) + shot.correction * progress +
        blend_offset(shot.blend);
    shot.next_event = push_shot_events(state, shot.result, shot.correction, shot.next_event, shot.elapsed);
    // The flight line is the shot's, drawn whichever way I look.
    extend_flight_line(state.my_flight_line, ball.position, state.tuning.flight_path);
    const bool following = state.mode == game_mode::following_shot;
    if (following && shot.elapsed >= shot.follow_seconds && shot.elapsed < shot.result.duration) {
        // Rolling out: I walk again, looking at my ball, which plays on.
        stop_following(state, ball.position);
    }
    if (shot.elapsed < shot.result.duration) {
        return;
    }

    const bool holed = shot.result.holed;
    // A lost ball is back where it was hit from: the camera was watching
    // where it went in.
    const glm::vec3 watched =
        shot.result.lost && !shot.result.trajectory.empty() ? shot.result.trajectory.back() + shot.correction : ball.position;
    // Lost in water, the ball is back where it was hit from, a stroke later;
    // a ball hit on the green costs two. Deflected from the green by a flag
    // put in its way, the stroke does not count (game/flight_flags.h).
    ball.strokes += shot.result.penalty_strokes;
    if (shot.result.replayed) {
        push_world_word(state, text_hud_stroke_replayed, ball.position);
        if (!is_online(state)) { ball.strokes = std::max(0, ball.strokes - 1); }
    }
    // Offline the flag in its way was mine: two strokes (Rule 11.2b).
    if (shot.result.deflected && !is_online(state) && ball.kind == ball_kind::scored) { ball.strokes += 2; }
    word_flag_penalty(state, shot.result, ball.position);
    if (shot.result.penalty_strokes > 0) {
        glm::vec3 consequence = watched;
        const terrain_sample at = sample_area(state.area, consequence);
        if (shot.result.lost && at.material == terrain_material::water) { consequence.y = at.water_level; }
        for (const shot_event& event : shot.result.events) {
            if (!shot.result.lost && event.kind == shot_event_kind::ball_hit) {
                consequence = shot_position_at(shot.result, event.time) + shot.correction;
                break;
            }
        }
        push_world_word(state, shot.result.lost ? text_hud_water_penalty : text_hud_ball_hit_penalty, consequence);
    }
    state.shot.reset();
    if (following) {
        stop_following(state, watched);
    }
    if (holed) {
        push_audio_event(state, audio_event_type::ball_cup, ball.position);
    }
    // Online the hole is over when the server says so (game/online_play.h).
    if (holed && !is_online(state)) { complete_current_hole(state); }
}

