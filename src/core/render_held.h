#pragma once

// What a golfer on foot has in their hands besides a bag being handled: the
// clubs carried, leant by the golfer's height, and in the other hand
// the turf, sand bottle or rake I hold to care for the course; and my figure
// and eyes while I put the ground right (game/course_care.h). GL-free.

#include "core/render_gear.h"
#include "game/game_state.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/render_data.h"

// Leans `figure`'s carried clubs (carried_club_lean, each spare's lean) as a
// golfer of that height holds them: one fixed angle for a height and club,
// whatever the ground, a hop or a bend does (owner).
void lean_carried_clubs(render_remote_avatar& figure, const game_state& game, const prop_catalog& props, cart_fit_memo& fits);
// The lean that keeps one club's head (its corners from its grip,
// club_fit::head_corners) clear of level ground, standing `eye_height` tall.
float carried_club_clear_lean(const prop_model& club, const club_fit& fit, float eye_height, const dap_hand_size& hand,
                              float meters_per_world_unit);

// A rake: its handle's and its head's length.
inline constexpr float rake_handle_meters = 1.6f;
inline constexpr float rake_head_meters = 0.5f;

// My figure down at the hole or mark I put right, bent for a rake, or drawing the rake to and fro.
void pose_care_work(render_remote_avatar& me, const game_state& game);
// My eyes gone with it, turned to what I do.
eye_pose care_eyes(const render_remote_avatar& me, const game_state& game, const glm::vec3& eye, const glm::vec3& target);

// Closes each hand that carries a flag, rake or sand bottle round its handle
// and opens the one turf lies on,
// before the hands are posed (core/watch_frame.h), and adds the flags carried on foot.
void close_hands(render_data& data, const game_state& game);
// What my other hand holds, at it as my figure is drawn.
void add_held(render_data& data, const game_state& game);
