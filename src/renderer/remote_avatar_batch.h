#pragma once

// Other players in the world marker batch: a chunky low-poly figure, on foot
// or sat in a cart's seat (the cart is drawn on its own, cart_batch.h), its
// hands on the wheel when driving, and their balls. Each player
// has a shirt tint; a group shares the colour of its members' caps. While they address their ball, their club is drawn at
// it as mine is, their hands on its grip; what they smoke and drink is held
// at their mouth (held_props.h). Each part of a figure and each ball is an
// instance of a canonical mesh (world_marker_batch.h), never a placed vertex. GL-free.

#include "game/gear_paint.h"
#include "game/seat_look.h"
#include "renderer/bag_club.h"
#include "renderer/dap_pose.h"
#include "renderer/held_props.h"
#include "renderer/swing_club.h"
#include "renderer/watch_pose.h"
#include "renderer/world_marker_batch.h"

#include <array>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <glm/vec3.hpp>

struct render_remote_avatar {
    glm::vec3 position{0.0f};  // feet, on the ground
    float yaw = 0.0f;          // see yaw_direction in physics/vector_math.h
    bool seated = false;    // in a cart's seat, `position` under it
    bool at_wheel = false;  // seated in the driver's seat
    // At the wheel: where the left and right hands hold it (cart_wheel_grips),
    // its hub and the way its face looks, away from the driver.
    std::optional<std::array<glm::vec3, 2>> wheel_hands;
    glm::vec3 wheel_hub{0.0f};
    glm::vec3 wheel_away{0.0f};
    // How far the right hand has let go of the wheel for the lap (cart_ride::hand_off_wheel).
    float hand_off_wheel = 0.0f;
    // Seated: whose cart (render_cart::owner), looking back over a shoulder
    // (game/seat_look.h) with the head turned `head_yaw` from the body's
    // facing (radians, left positive), and where each arm's wrist rests on
    // the seat back's top (left, right; reach_seat_backs in core/render_gear.h).
    std::uint64_t seat_cart = 0;
    seat_look_pose look_back{};
    float head_yaw = 0.0f;
    std::optional<std::array<glm::vec3, 2>> seat_back_wrists;
    std::uint64_t player_id = 0;  // picks the tint
    float scale = 1.0f;  // their height over the standard golfer's (game/body_shape.h)
    std::uint64_t group_id = 0;   // 0: none
    // What they smoke and drink while they use it.
    std::optional<render_item_use> smoking;
    std::optional<render_item_use> drinking;
    // Addressing their ball: the club in their hands, as append_swing_club
    // draws it, and their feet where the stance puts them (lead, trail).
    std::optional<render_club_pose> swing;
    std::optional<std::array<glm::vec3, 2>> stance_feet;
    // Their bag's model while it is on their back, and the club in their
    // hand (bag_batch.h); empty for none.
    std::string bag_model;
    gear_paint bag_paint;
    std::vector<render_bag_club> bag_clubs;  // the clubs standing in it
    std::string carried_club_model;
    float carried_club_loft_degrees = 0.0f;
    // The other clubs carried, bundled in the same hand behind it, heads
    // fanned out (renderer/bag_batch.h carried_club_frame).
    std::vector<render_bag_club> carried_spares;
    bool left_handed = false;
    // Handling their bag or a club: their hand reaching to this point.
    std::optional<glm::vec3> reach;
    std::optional<dap_hand_pose> dap;
    std::optional<watch_pose> watch;
    // How far they bend their knees (0 to 1): handling a bag or a club, or
    // crouched reading the green.
    float crouch = 0.0f;
    // Pushing at a tipped cart: leaning in, hands out to it, at this world
    // point of its side (pose_for_push turns the figure to it).
    std::optional<glm::vec3> push;
    // The hands at their arms' ends that no other path draws (left, right;
    // renderer/figure_arms.h figure_hands): everyone's hands are always seen.
    std::array<std::optional<dap_hand_pose>, 2> hands;
};

struct render_remote_ball {
    glm::vec3 position{0.0f};  // the drawn ball's centre
    std::uint64_t player_id = 0;
};

glm::vec3 remote_tint(const figure_colors& colors, std::uint64_t player_id);
glm::vec3 group_highlight(const figure_colors& colors, std::uint64_t group_id);

// `eye_height` is the walking eye height: the figure stands a little taller,
// and sits on a cart's seat where my eyes are at its wheel. `ball_radius` is the
// ball's drawn radius, which places a swinging club.
// Who looks at a figure. Others, mirrors and shadows see all of it. From
// its own eyes, as in life through a narrower picture, only what is out in
// front: the forearms (an arm without an elbow from halfway down) and, over
// the ball, the shoes on the stance. One pose either way.
enum class figure_view : std::uint8_t { whole, own_eyes };
void append_remote_avatar(world_marker_batch& batch, const render_remote_avatar& avatar, float eye_height, float ball_radius,
                          const scene_colors& colors, figure_view view = figure_view::whole);
// `glow` is the ball's glow floor (glow_floors::ball).
void append_remote_ball(world_marker_batch& batch, const render_remote_ball& ball, float radius, const figure_colors& colors,
                        float glow);

// A figure in a dap: stood at `feet`, where the pair has it, turned to its
// partner, its right arm bent out to the pose's hand and nothing else in hand or mouth.
void pose_for_dap(render_remote_avatar& figure, const dap_hand_pose& pose, const glm::vec3& feet);

// A figure straining against a cart at `point`, turned to it.
void pose_for_push(render_remote_avatar& figure, const glm::vec3& point);

// What they smoke and drink, held at their figure's mouth, its models from
// `props`; none when they use nothing.
std::optional<prop_holder> remote_prop_holder(const render_remote_avatar& avatar, float eye_height, const prop_catalog& props);

// Vertices the draw places for a figure on foot, and for one sat in a cart.
std::size_t remote_figure_vertex_count();
std::size_t remote_seated_vertex_count();
