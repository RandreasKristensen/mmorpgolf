#pragma once

// Golf bags and carried clubs as drawn (their models in assets/world/props/):
// every cart with the bags strapped at its mounts, a bag set down standing
// leant back on its stand, one slung across a figure's back, and the club a
// figure carries walking, held at its side head down; and a bag or club
// being handled, on its way between two of those. Each bag in its owner's
// bag paint. Drawn into the prop batch (prop_batch.h). GL-free.

#include "game/lighting_loader.h"
#include "game/prop_loader.h"
#include "renderer/prop_batch.h"
#include "renderer/render_data.h"

#include <cstddef>
#include <optional>

#include <glm/mat4x4.hpp>

// A bag's model frame: set down, and on `figure`'s back (`eye_height` its eyes').
glm::mat4 ground_bag_frame(const render_ground_bag& bag, const prop_model& model);
// A fallen golfer's bag lying on the ground beside the body, its mouth towards the head, its pocket up.
glm::mat4 lying_bag_frame(const render_lying_body& body, const prop_model& model);
glm::mat4 back_bag_frame(const render_remote_avatar& figure, float eye_height, const prop_model& model);
// A club `figure` carries: its grip in the hand on the golfer's side, its head
// ahead, leant `lean` from upright and turned `fan` about the grip (radians).
glm::mat4 carried_club_frame(const render_remote_avatar& figure, float eye_height, const prop_model& model,
                             float lean = carried_club_level_lean, float fan = 0.0f);
// How far the `spare`th spare is turned from the club in hand.
float carried_spare_fan(std::size_t spare);

// A club lying on the ground: its head at `club.position`, face up, its
// shaft along the ground the way `club.yaw` points.
glm::mat4 lying_club_frame(const render_lying_club& club, const prop_model& model, float head_scale = 1.0f);

// A club stood head up in the bag whose frame is `bag_frame`, its grip down
// in the bag, its head just out of `bag`'s mouth.
glm::mat4 club_in_bag_frame(const glm::mat4& bag_frame, const prop_model& bag, const prop_model& club);
// The same in its own opening (the bag's slot_N point for club N of its
// order: where it stands and how high its row stands), leant out of the
// bag's middle with its toe pointing that way, lifted `club.lift` out.
glm::mat4 bag_club_frame(const glm::mat4& bag_frame, const prop_model& bag, const prop_model& model, const render_bag_club& club);
// The opening for a club in bag order, in the bag model's frame.
glm::vec3 bag_slot(const prop_model& bag, std::size_t slot);
// Every club standing in the bag whose frame is `bag_frame`.
void append_bag_clubs(prop_batch& batch, const glm::mat4& bag_frame, const prop_model& bag,
                      const std::vector<render_bag_club>& clubs, const prop_catalog& props, const glow_floors& glow);

// The club and the hand holding it during a return (grip first) or draw
// (lifted by its head, then turned and passed to the grip). Progress is 0..1
// for that half of a swap. The figure may keep walking throughout.
struct handled_club_pose {
    glm::mat4 frame{1.0f};
    glm::vec3 hand{0.0f};
};
handled_club_pose handling_club_pose(const render_remote_avatar& figure, float eye_height,
                                    const glm::mat4& bag_frame, const prop_model& bag, const prop_model& club,
                                    float progress, bool drawing);
// Where `prop` is on its way: `t` of the way from its `from` frame to its
// `to`, turning between them, lifted by its arc.
glm::mat4 handled_prop_frame(const render_handled_prop& prop);

// Every cart in `data` with its strapped bags, every bag set down, and every
// bag and club being handled; the cart at `glass_alone` without its rear-view
// glass, drawn on its own (renderer/cart_mirror.h).
void append_carts_and_bags(prop_batch& batch, const render_data& data, const prop_catalog& props, const scene_colors& colors,
                           std::optional<std::size_t> glass_alone = std::nullopt);

// What `figure` carries: its bag on its back and the club in its hand while
// walking, its heads `club_head_scale` times their size (render_data::club_head_scale).
void append_figure_gear(prop_batch& batch, const render_remote_avatar& figure, float eye_height, const prop_catalog& props,
                        const scene_colors& colors, float club_head_scale);
