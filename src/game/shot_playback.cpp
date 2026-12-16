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
#include <cmath>

// Releasing control changes neither the eyes nor the body.
void stop_following(game_state& state) {
    state.mode = game_mode::walking;
}

// Moves the ball along the playing shot; a holed shot completes the hole
// once it has finished playing.
void update_shot_playback(game_state& state, const float dt) {
    if (state.address.follow_elapsed) {
        const club_definition* club = find_club(state.clubs, state.address.setup.club_id);
        *state.address.follow_elapsed += dt;
        const bool still = (state.mode == game_mode::walking || state.mode == game_mode::following_shot) &&
            state.player.speed == 0.0f && !state.handling && !state.ride &&
            !state.bag_view && !state.watch.held;
        if (!still || club == nullptr) {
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
    if (following) {
        const glm::vec3 eye = state.player.position + state.address.eye_offset;
        const glm::vec3 watched = shot.result.lost && shot.elapsed >= shot.result.duration && !shot.result.trajectory.empty()
            ? shot.result.trajectory.back() : ball.position;
        const glm::vec3 delta = watched - eye;
        const float level = horizontal_distance(eye, watched);
        if (level > 0.0001f) {
            const float blend = std::min(1.0f, dt / std::max(dt, state.tuning.camera.address_snap_seconds));
            const float yaw = yaw_towards(eye, watched);
            state.look.head_yaw = wrap_angle(state.look.head_yaw + wrap_angle(yaw - view_yaw(state)) * blend);
            state.look.pitch += (std::atan2(delta.y, level) - state.look.pitch) * blend;
        }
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
    if (shot.source) { ball.relief = relief_after_shot(state.area, shot.source->record.setup, shot.result, ball.relief.previous_teed); }
    state.shot.reset();
    if (following) {
        stop_following(state);
    }
    if (holed) {
        push_audio_event(state, audio_event_type::ball_cup, ball.position);
    }
    // Online the hole is over when the server says so (game/online_play.h).
    if (holed && !is_online(state)) { complete_current_hole(state); }
}

