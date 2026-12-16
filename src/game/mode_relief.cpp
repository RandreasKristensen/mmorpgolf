#include "game/relief_play.h"
#include "game/mode_dispatch.h"
#include "game/hub_flow.h"
#include "game/motion_sync.h"

void record_relief(game_state& state, const relief_kind choice, const glm::vec3& point) {
    const auto result = selected_relief(state);
    if (!result || !state.ball) { return; }
    if (is_online(state)) {
        net_command command;
        command.type = net_command_type::take_relief;
        command.relief_choice = choice;
        command.placed = point;
        command.stroke = state.ball->strokes;
        state.hub_flow.ball_request = command.type;
        state.hub_flow.ball_updates = state.online.ball_updates;
        if (!request_tee_action(state, command)) { state.hub_flow.ball_request.reset(); }
        return;
    }
    state.ball->position = result->position;
    state.ball->strokes += result->penalty;
    state.ball->place = result->teed ? ball_place::teed : ball_place::at_rest;
    state.ball->relief.required = false;
    state.my_flight_line = {};
}
