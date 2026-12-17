#pragma once

// A figure's two arms in the world (remote_avatar_batch.h draws them) and the
// hands at their ends: hanging, in the lap, on the wheel, looking back over a
// shoulder with the hand on the seat back's top (game/seat_look.h), reaching,
// pushing, swinging, the dap's and the raised watch's. One path for the
// figure, my first-person forearms, the arm the watch rises from and the hands.
// A hand no other path draws is the watch's fist (watch_pose.h), so a hand
// looks the same raised to the watch and at rest. GL-free.

#include "renderer/dap_pose.h"

#include <array>
#include <optional>

#include <glm/vec3.hpp>

struct render_remote_avatar;

struct figure_arm {
    glm::vec3 shoulder{0.0f};
    glm::vec3 elbow{0.0f};  // a straight arm's halfway
    glm::vec3 wrist{0.0f};
    bool bent = false;  // drawn with a ball at the elbow
    // Its hand is another path's: the club's grip, the dap or the raised watch.
    bool hand_elsewhere = false;
    glm::vec3 palm{0.0f};  // the way the resting hand's palm faces
    float grip = 1.0f;     // the resting hand's: 1 a fist, 0 open
    // How far the resting hand closes round a bar at `wrist` (the wheel's
    // rim): at 1 the palm is centred there, its open fingers `fingers`.
    float holding = 0.0f;
    glm::vec3 fingers{0.0f};
};

// Left, then right. `eye_height` is the figure's walking eye height as drawn
// (scaled); `ball_radius` places a swinging club. Without `with_watch`, the
// raised watch's arm is the one it rises from.
std::array<figure_arm, 2> figure_arms(const render_remote_avatar& figure, float eye_height, float ball_radius,
                                      bool with_watch = true);

// The hands at the ends of figure_arms that no other path draws, `size` big
// (its curl_radians a fist's).
std::array<std::optional<dap_hand_pose>, 2> figure_hands(const render_remote_avatar& figure, float eye_height,
                                                         float ball_radius, const dap_hand_size& size);
