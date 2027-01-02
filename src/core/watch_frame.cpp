#include "core/watch_frame.h"

#include "game/address_play.h"
#include "game/address_view.h"
#include "game/mode_dispatch.h"
#include "game/remote_players.h"
#include "game/seated_body.h"
#include "game/shot_simulation.h"
#include "game/watch_action.h"
#include "physics/vector_math.h"
#include "renderer/figure_arms.h"
#include "renderer/compass_pose.h"
#include "renderer/figure_shape.h"
#include "renderer/watch_pose.h"

#include <glm/trigonometric.hpp>

#include <cmath>

void add_watches(render_data& data, const game_state& game) {
    dap_hand_size fist = golfer_hand_size(game.tuning);
    fist.curl_radians = glm::radians(game.tuning.player.watch.fist_curl_degrees);
    const float ball_radius = game.tuning.scale.ball_visual_radius_meters;
    const auto add_hands = [&](render_remote_avatar& figure) {
        figure.hands = figure_hands(figure, game.tuning.camera.walking_eye_height * figure.scale, ball_radius, fist);
    };
    if (data.my_figure) {
        if (const float raised = my_compass_raise(game); raised > 0.0f) {
            data.my_figure->compass = compass_pose_for(*data.my_figure, my_watch_eye(game), raised, game.tuning);
        }
        data.my_figure->watch = watch_pose_for(*data.my_figure, my_watch_eye(game), my_watch_raise(game), game.tuning);
        add_hands(*data.my_figure);
    }
    for (auto& figure : data.remote_avatars) {
        const auto player = game.online.players.find(figure.player_id);
        const net_motion* motion = player != game.online.players.end() && player->second.motion ? &*player->second.motion : nullptr;
        const float height = (game.tuning.camera.walking_eye_height +
            (game.tuning.green_read.eye_height - game.tuning.camera.walking_eye_height) * figure.crouch) * figure.scale;
        eye_view eye{figure.position + world_up * height, yaw_direction(figure.yaw)};
        if (figure.seated) {
            eye.position = figure.position + seated_eye_offset(figure.sitting, figure.look_back.twist, figure.yaw,
                                                               height * figure_height_scale);
        }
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
        if (const float up = motion ? watch_raise_at(motion->compass, game.online.server_now, game.tuning.player.compass) : 0.0f;
            up > 0.0f) {
            figure.compass = compass_pose_for(figure, eye, up, game.tuning);
        }
        figure.watch = watch_pose_for(figure, eye, raised, game.tuning);
        add_hands(figure);
    }
}
