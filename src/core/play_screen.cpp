#include "core/play_screen.h"

#include "game/group_round.h"
#include "game/mode_dispatch.h"

play_frame play_frame_for(const game_state& game, const bool pause_active, const bool escape_pressed, const bool panel_open) {
    if (game.hub_flow.screen != hub_screen::none || !game.hub_flow.travel_course.empty()) {
        return play_frame{play_screen::hub_menu, true};
    }
    if (round_results_shown(game)) {
        return play_frame{play_screen::results, is_online(game)};
    }
    const bool opens_pause = escape_pressed && !panel_open && !game.course_map_active && game.mode == game_mode::walking && !game.bag_view &&
        !game.pacing && !game.hub_flow.ball_request && !game.relief && !game.address.approaching;
    if (pause_active || opens_pause) {
        return play_frame{play_screen::pause, is_online(game)};
    }
    return play_frame{play_screen::round, true};
}
