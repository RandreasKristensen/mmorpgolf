#include "core/watch_frame.h"

#include "game/address_play.h"
#include "game/address_view.h"
#include "game/mode_dispatch.h"
#include "game/remote_players.h"
#include "game/shot_simulation.h"
#include "game/watch_action.h"
#include "physics/vector_math.h"
#include "renderer/watch_pose.h"

#include <cmath>

void add_watches(render_data& data, const game_state& game) {
    if (data.my_figure) {
        data.my_figure->watch = watch_pose_for(*data.my_figure, my_watch_eye(game), my_watch_raise(game), game.tuning);
    }
    for (auto& figure : data.remote_avatars) {
        const auto player = game.online.players.find(figure.player_id);
        const net_motion* motion = player != game.online.players.end() && player->second.motion ? &*player->second.motion : nullptr;
        const float height = (game.tuning.camera.walking_eye_height +
            (game.tuning.green_read.eye_height - game.tuning.camera.walking_eye_height) * figure.crouch) * figure.scale;
        eye_view eye{figure.position + world_up * height, yaw_direction(figure.yaw)};
        if (figure.swing) {
            const auto address = remote_address_pose(game, figure.player_id);
            if (const club_definition* club = address ? find_club(game.clubs, address->setup.club_id) : nullptr) {
                eye.position = address_eye(game.area, address->setup, club->spec, golfer_scale_of(game, figure.player_id),
                                       down_look(game.tuning.camera), game.tuning).position;
            }
        }
        if (motion) {
            eye.direction = yaw_direction(motion->gaze_yaw) * std::cos(motion->gaze_pitch) + world_up * std::sin(motion->gaze_pitch);
        }
        const float raised = motion ? watch_raise_at(motion->watch, game.online.server_now, game.tuning.player.watch) : 0.0f;
        figure.watch = watch_pose_for(figure, eye, raised, game.tuning);
    }
}
