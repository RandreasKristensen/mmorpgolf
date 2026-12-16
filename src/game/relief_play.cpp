#include "game/relief_play.h"
#include "game/relief_drop.h"
#include "game/penalty_area.h"
#include "game/game_state.h"
#include "game/mode_dispatch.h"
#include "game/motion_sync.h"
#include "game/rangefinder.h"
#include "game/player_jump.h"
#include "game/text_ids.h"
#include "game/walking.h"
#include "physics/vector_math.h"
#include <algorithm>
#include <cmath>

namespace {
glm::vec3 pin_of(const game_state& state) {
    return state.ball->hole && *state.ball->hole < state.area.cups.size()
        ? state.area.cups[*state.ball->hole].centre : state.ball->position + glm::vec3(0, 0, 1);
}
}

float relief_club_length(const game_state& state) {
    float length = 0.0f;
    // The full bag is the equipment set in this alpha, including clubs laid down.
    for (const auto& club : state.clubs) {
        if (club.club_class != "putter") { length = std::max(length, club.spec.length_meters); }
    }
    return length / state.tuning.scale.meters_per_world_unit;
}

void open_relief(game_state& state) {
    if (!ball_in_play(state) || shot_playing(state) || !state.ball->relief.available || state.ride ||
        state.hub_flow.ball_request || state.address.swing_elapsed || state.handling ||
        (is_online(state) && (!state.online.room_ready || !state.online.room || state.online.status != net_status::connected))) { return; }
    if (state.player.vertical.speed != 0.0f ||
        std::abs(state.player.position.y-terrain_height(state.area,state.player.position)) > airborne_height) { return; }
    state.bag_view.reset();
    state.course_map_active = false;
    state.address.approaching = false;
    state.mode = game_mode::walking;
    state.relief = relief_selection{relief_kind::replay, state.ball->position, std::nullopt};
    stop_walking(state);
}

std::optional<relief_result> selected_relief(const game_state& state) {
    if (!state.relief || !state.ball) { return std::nullopt; }
    if (state.relief->submitted) { return state.relief->submitted; }
    return resolve_relief(state.area, state.ball->relief, state.ball->position, pin_of(state), state.ball->kind,
        state.relief->choice, state.relief->drop, relief_club_length(state), state.tuning);
}

bool update_relief(game_state& state, const game_input& input) {
    if (!state.relief) { return false; }
    if (!ball_in_play(state) || shot_playing(state) || input.cancel || input.drop_practice_ball) {
        state.relief.reset(); return true;
    }
    const auto choices = relief_options(state.area, state.ball->relief, state.ball->position);
    if (choices.empty()) { state.relief.reset(); return true; }
    const auto selected = std::find(choices.begin(), choices.end(), state.relief->choice);
    const int index = selected == choices.end() ? 0 : static_cast<int>(selected - choices.begin());
    const int count = static_cast<int>(choices.size());
    const int next = (index + input.relief_steps % count + count) % count;
    state.relief->choice = choices[static_cast<std::size_t>(next)];
    state.look.head_yaw = wrap_angle(state.look.head_yaw + input.look_yaw);
    state.look.pitch = std::clamp(state.look.pitch + input.look_pitch, -state.tuning.player.max_look_pitch,
        state.tuning.player.max_look_pitch);
    const auto hit = ground_hit(state.area, first_person_eye(state), first_person_look(state), state.tuning.rangefinder, state.tuning.scale);
    if (hit) {
        state.relief->drop = *hit;
        if (state.relief->choice == relief_kind::back_on_line || state.relief->choice == relief_kind::bunker_outside) {
            const auto& context = state.ball->relief;
            const glm::vec3 ref = relief_reference(state.area,context,state.ball->position);
            const glm::vec3 away = safe_normalize(horizontal(ref - pin_of(state)), glm::vec3(0, 0, 1));
            state.relief->drop = ref + away * std::max(0.0f, glm::dot(horizontal(*hit - ref), away));
        }
    }
    if (input.interact) {
        const auto result = selected_relief(state);
        if (!result) { state.notice = game_notice{text_relief_invalid, 0.0f, message_severity::error}; return true; }
        state.relief->submitted = settled_relief(state.area,state.ball->relief,state.ball->position,pin_of(state),state.ball->kind,
            state.relief->choice,state.relief->drop,relief_club_length(state),state.tuning,state.place.green_stimp_feet);
        if (!state.relief->submitted) { return true; }
        record_relief(state, state.relief->choice, state.relief->drop);
        if (!state.hub_flow.ball_request) { state.relief.reset(); }
    }
    return true;
}
