#pragma once

// A figure's two arms in the world (remote_avatar_batch.h draws them) and the
// hands at their ends: hanging, in the lap, on the wheel, looking back over a
// shoulder with the hand on the seat back's top (game/seat_look.h), reaching,
// pushing, swinging, the dap's and the raised watch's. One path for the
// figure, my first-person forearms, the arm the watch rises from and the hands.
// A hand no other path draws is the watch's fist (watch_pose.h), so a hand
// looks the same raised to the watch and at rest. A hand going from one pose
// to another turns as a whole the shortest way (hand_turned), through a
// relaxed pose between where the turn would be too far for a forearm to make
// directly, so it never spins or bends back. GL-free.

#include "renderer/dap_pose.h"

#include <array>
#include <optional>

#include <glm/vec3.hpp>

struct held_bar;
struct render_remote_avatar;

// Which way a hand's open fingers point and its palm faces, square to each other.
struct hand_frame {
    glm::vec3 fingers{0.0f};
    glm::vec3 facing{0.0f};
};
// `t` of the way from `from` to `to`, turning the whole hand the shortest way.
hand_frame hand_turned(const hand_frame& from, const hand_frame& to, float t);
// `hand`, at the end of a forearm that pointed `from_along` (elbow to wrist),
// carried round as the forearm turned to point `along` and relaxed onto it:
// its fingers in line with it, turned no more than the forearm turned.
hand_frame relaxed_hand(const hand_frame& hand, const glm::vec3& from_along, const glm::vec3& along);

struct figure_arm {
    glm::vec3 shoulder{0.0f};
    glm::vec3 elbow{0.0f};  // a straight arm's halfway
    glm::vec3 wrist{0.0f};
    bool bent = false;  // drawn with a ball at the elbow
    // Its hand is another path's: the club's grip, the dap or the raised watch.
    bool hand_elsewhere = false;
    glm::vec3 palm{0.0f};  // the way the resting hand's palm faces, its fingers along the forearm
    float grip = 1.0f;     // the resting hand's: 1 a fist, 0 open
    // The resting hand's own directions where the pose sets them: round the
    // wheel's rim, on the seat back and on the way between.
    std::optional<hand_frame> hand;
    // How far the hand is closed round a bar, each finger joint bent `bend`
    // radians, rather than by `grip`.
    float round_bar = 0.0f;
    float bend = 0.0f;
};

// The way `arm`'s resting hand points and faces.
hand_frame resting_hand(const figure_arm& arm);

// The hand closed round `bar` with its palm towards `palm`, and from its wrist
// to the bar's middle: against the palm's front, inside the curled fingers.
hand_frame hand_round(const held_bar& bar, const glm::vec3& palm, bool right);
glm::vec3 held_bar_offset(const held_bar& bar, const glm::vec3& palm, bool right, const dap_hand_size& size);

// Left, then right. `eye_height` is the figure's walking eye height as drawn
// (scaled); `ball_radius` places a swinging club. Without `with_watch`, the
// raised watch's and compass's arms are the ones they rise from.
// Whether `figure`'s compass is up in its hand: raised, and that hand free
// of the cart, the club, a reach and the dap.
bool compass_held_up(const render_remote_avatar& figure);
std::array<figure_arm, 2> figure_arms(const render_remote_avatar& figure, float eye_height, float ball_radius,
                                      bool with_watch = true);

// The hands at the ends of figure_arms that no other path draws, `size` big
// (its curl_radians a fist's). Without `with_watch`, the raised watch's hand
// is the one at rest.
std::array<std::optional<dap_hand_pose>, 2> figure_hands(const render_remote_avatar& figure, float eye_height,
                                                         float ball_radius, const dap_hand_size& size,
                                                         bool with_watch = true);
