#include "renderer/bag_batch.h"

#include "physics/vector_math.h"
#include "renderer/camera_local.h"
#include "renderer/cart_batch.h"
#include "renderer/figure_shape.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/trigonometric.hpp>

namespace {
// Set down, a bag leans back on its stand this far from upright; slung on
// a back it crosses it at this angle, its bottom at the hips.
constexpr float stand_lean_degrees = 14.0f;
// A bag lying beside a body: its round and the gap to the body's box.
constexpr float lying_bag_radius = 0.15f;
constexpr float lying_bag_gap = 0.04f;
constexpr float back_tilt_degrees = 22.0f;
// Its bottom against the hips, as shares of the figure's eye height: this
// high, this far behind the figure.
constexpr float back_bottom_height_share = 0.3f;
constexpr float back_out_share = 0.135f;
// Spares bundled with a carried club turn this far apart about the grip.
constexpr float carried_fan_degrees = 12.0f;
// A stooping golfer's club hand stays this far off the ground (of their height).
constexpr float carried_lowest_hand = 0.12f;
// Leave room under the grip and above the mouth for the club's head.
constexpr float bag_bottom_clearance = 0.04f;
constexpr float bag_head_clearance = 0.08f;
// Clubs lean out of the bag's middle, as packed clubs do, this far for one
// standing this far out (world units): their heads spread apart.
constexpr float bag_fan_degrees = 14.0f;
constexpr float bag_fan_reach = 0.12f;
// A club lying on the ground: its head this high, resting on the grass.
constexpr float lying_club_lift = 0.03f;

const prop_model* find_model(const prop_catalog& props, const std::string& id) {
    const auto found = props.find(id);
    return found != props.end() ? &found->second : nullptr;
}
}

glm::mat4 ground_bag_frame(const render_ground_bag& bag, const prop_model& model) {
    const glm::vec3 front = yaw_direction(bag.yaw);
    const float lean = glm::radians(stand_lean_degrees);
    const glm::vec3 up = world_up * std::cos(lean) - front * std::sin(lean);
    return posed_model(bag.position, up, front, glm::vec3(1.0f)) * glm::translate(glm::mat4(1.0f), -model.point("hang"));
}

glm::mat4 lying_bag_frame(const render_lying_body& body, const prop_model& model) {
    const glm::vec3 along = yaw_direction(body.yaw);
    const glm::vec3 beside = yaw_left(along) * (body.half_width + lying_bag_radius + lying_bag_gap);
    const float length = model.point("mouth").y - model.point("hang").y;
    glm::vec3 bottom = body.position - along * (0.5f * length) + beside;
    bottom.y = body.ground[1] + lying_bag_radius;
    return posed_model(bottom, along, world_up, glm::vec3(1.0f)) * glm::translate(glm::mat4(1.0f), -model.point("hang"));
}

glm::mat4 back_bag_frame(const render_remote_avatar& figure, const float eye_height, const prop_model& model) {
    const glm::vec3 forward = yaw_direction(figure.yaw);
    const glm::vec3 left = yaw_left(forward);
    const float tilt = glm::radians(back_tilt_degrees);
    const glm::vec3 up = world_up * std::cos(tilt) + left * std::sin(tilt);
    const glm::vec3 bottom =
        figure.position + world_up * (eye_height * back_bottom_height_share) - forward * (eye_height * back_out_share);
    // Its pocket faces out, away from the back.
    return posed_model(bottom, up, -forward, glm::vec3(1.0f)) * glm::translate(glm::mat4(1.0f), -model.point("hang"));
}

float carried_spare_fan(const std::size_t spare) {
    return (spare % 2 == 0 ? 1.0f : -1.0f) * static_cast<float>(spare / 2 + 1) * glm::radians(carried_fan_degrees);
}

glm::mat4 carried_club_frame(const render_remote_avatar& figure, const float eye_height, const prop_model& model, const float lean,
                             const float fan) {
    const glm::vec3 facing = yaw_direction(figure.yaw);
    const glm::vec3 side = -yaw_left(facing) * (figure.left_handed ? -1.0f : 1.0f);
    const glm::vec3 forward = yaw_direction(figure.yaw + fan);
    // The model's y runs up the shaft from the head; its z is where the face looks.
    const glm::vec3 up = world_up * std::cos(lean) - forward * std::sin(lean);
    const float h = eye_height * figure_height_scale;
    const float drop = figure_crouch_drop * glm::clamp(figure.crouch, 0.0f, 1.0f);
    const glm::vec3 hand = figure_hanging_hand_at(figure.stoop);
    const glm::vec3 grip = figure.position + world_up * (std::max(carried_lowest_hand, hand.y - drop) * h) + side * (hand.x * h) +
        facing * (hand.z * h) + figure.carried_club_hold;
    return posed_model(grip, up, forward, glm::vec3(1.0f)) * glm::translate(glm::mat4(1.0f), -model.point("grip"));
}

void append_carts_and_bags(prop_batch& batch, const render_data& data, const prop_catalog& props, const scene_colors& colors,
                           const std::optional<std::size_t> glass_alone) {
    const glow_floors& glow = colors.glow;
    for (std::size_t i = 0; i < data.carts.size(); ++i) {
        const render_cart& cart = data.carts[i];
        const prop_model* cart_model = find_model(props, cart.model);
        if (cart_model == nullptr) {
            continue;
        }
        append_cart_model(batch, cart, *cart_model, colors, glass_alone != i);
        for (const auto& [mount, bag] : cart.bags) {
            const prop_model* bag_model = find_model(props, bag.model);
            if (bag_model != nullptr && cart_model->mounts.count(mount) != 0) {
                const glm::mat4 frame = mounted_frame(cart_frame(cart), cart_model->mount(mount), *bag_model);
                append_prop_model(batch, *bag_model, frame, glow, std::nullopt, bag_paint_color(colors.figures, bag.paint));
                append_bag_clubs(batch, frame, *bag_model, bag.clubs, props, glow);
            }
        }
    }
    for (const render_ground_bag& bag : data.ground_bags) {
        if (const prop_model* model = find_model(props, bag.model)) {
            const glm::mat4 frame = ground_bag_frame(bag, *model);
            append_prop_model(batch, *model, frame, glow, std::nullopt, bag_paint_color(colors.figures, bag.paint));
            append_bag_clubs(batch, frame, *model, bag.clubs, props, glow);
        }
    }
    for (const render_lying_club& club : data.lying_clubs) {
        if (const prop_model* model = find_model(props, club.model)) {
            append_club_model(batch, *model, lying_club_frame(club, *model, data.club_head_scale), club.loft_degrees, glow,
                data.club_head_scale);
        }
    }
    for (const render_lying_body& body : data.lying_bodies) {
        if (const prop_model* model = find_model(props, body.bag_model)) {
            append_prop_model(batch, *model, lying_bag_frame(body, *model), glow, std::nullopt, bag_paint_color(colors.figures, body.bag_paint));
        }
    }
    for (const render_handled_prop& prop : data.handled_props) {
        if (const prop_model* model = find_model(props, prop.model)) {
            const std::optional<glm::vec3> paint =
                prop.paint ? std::optional<glm::vec3>(bag_paint_color(colors.figures, *prop.paint)) : std::nullopt;
            const glm::mat4 frame = handled_prop_frame(prop);
            if (model->kind == "club") {
                append_club_model(batch, *model, frame, prop.club_loft_degrees, glow, prop.club_head_scale);
            } else {
                append_prop_model(batch, *model, frame, glow, std::nullopt, paint);
                append_bag_clubs(batch, frame, *model, prop.bag_clubs, props, glow);
            }
        }
    }
}

glm::vec3 bag_slot(const prop_model& bag, const std::size_t slot) {
    std::size_t last = 1;
    while (bag.points.count("slot_" + std::to_string(last + 1)) != 0) { ++last; }
    return bag.point("slot_" + std::to_string(std::min(slot + 1, last)));
}

glm::mat4 bag_club_frame(const glm::mat4& bag_frame, const prop_model& bag, const prop_model& model, const render_bag_club& club) {
    const glm::vec3 at = bag_slot(bag, club.slot) - bag.point("mouth");
    const glm::vec3 out(at.x, 0.0f, at.z);
    const float lean = glm::radians(bag_fan_degrees) * std::min(1.0f, glm::length(out) / bag_fan_reach);
    // Leant about the opening it stands through, at the mouth.
    const glm::mat4 fanned = glm::length(out) > 0.0f ? glm::rotate(glm::mat4(1.0f), lean, glm::normalize(glm::cross(world_up, out)))
                                                     : glm::mat4(1.0f);
    const glm::vec3 opening = bag.point("mouth") + glm::vec3(at.x, 0.0f, at.z);
    // Turned about its shaft so its toe (+x, head up) points out of the bag's
    // middle, the strap side's for one standing there: the heads spread like
    // a bunch of flowers, each sole and its stamp up to the eye.
    const glm::vec3 toe = glm::length(out) > 0.0f ? glm::normalize(out) : glm::vec3(0.0f, 0.0f, -1.0f);
    const glm::mat4 turned = glm::rotate(glm::mat4(1.0f), std::atan2(-toe.z, toe.x), world_up);
    return glm::translate(bag_frame, glm::vec3(0.0f, at.y, 0.0f) + world_up * club.lift) * glm::translate(glm::mat4(1.0f), opening) *
        fanned * turned * glm::translate(glm::mat4(1.0f), -bag.point("mouth")) * club_in_bag_frame(glm::mat4(1.0f), bag, model);
}

void append_bag_clubs(prop_batch& batch, const glm::mat4& bag_frame, const prop_model& bag,
                      const std::vector<render_bag_club>& clubs, const prop_catalog& props, const glow_floors& glow) {
    for (const render_bag_club& club : clubs) {
        if (const prop_model* model = find_model(props, club.model)) {
            append_club_model(batch, *model, bag_club_frame(bag_frame, bag, *model, club), club.loft_degrees, glow);
        }
    }
}

glm::mat4 lying_club_frame(const render_lying_club& club, const prop_model& model, const float head_scale) {
    // The model's y runs up the shaft from the head; its z is where the face looks: up, lying,
    // a head drawn larger lifted as much more.
    return posed_model(club.position + world_up * (lying_club_lift * head_scale), yaw_direction(club.yaw), world_up, glm::vec3(1.0f)) *
        glm::translate(glm::mat4(1.0f), -model.point("face"));
}

glm::mat4 club_in_bag_frame(const glm::mat4& bag_frame, const prop_model& bag, const prop_model& club) {
    // The model's y runs up the shaft from its head: head up is its y down the bag.
    const float depth = std::min(bag.point("mouth").y - bag.point("hang").y - bag_bottom_clearance,
                                 club.point("grip").y - club.point("face").y - bag_head_clearance);
    return bag_frame * glm::translate(glm::mat4(1.0f), bag.point("mouth") - world_up * depth) *
        glm::scale(glm::mat4(1.0f), glm::vec3(-1.0f, -1.0f, 1.0f)) * glm::translate(glm::mat4(1.0f), -club.point("grip"));
}

handled_club_pose handling_club_pose(const render_remote_avatar& figure, const float eye_height,
                                    const glm::mat4& bag_frame, const prop_model& bag, const prop_model& club,
                                    const float progress, const bool drawing) {
    const glm::vec3 grip = club.point("grip");
    const glm::vec3 head = club.point("face");
    const glm::mat4 seated = club_in_bag_frame(bag_frame, bag, club);
    const glm::vec3 mouth = glm::vec3(bag_frame * glm::vec4(bag.point("mouth"), 1.0f));
    const glm::vec3 up = glm::normalize(glm::vec3(bag_frame[1]));
    // Pull the grip completely clear before the shaft turns over the rim.
    glm::mat4 clear = seated;
    clear[3] += glm::vec4(up * (glm::dot(mouth - glm::vec3(seated * glm::vec4(grip, 1.0f)), up) + bag_head_clearance), 0.0f);
    const glm::mat4 carried = carried_club_frame(figure, eye_height, club, figure.carried_club_lean);
    const float t = glm::clamp(progress, 0.0f, 1.0f);
    const bool turning = drawing ? t >= 0.5f : t < 0.5f;
    const float phase = t < 0.5f ? t * 2.0f : (t - 0.5f) * 2.0f;
    const float eased = phase * phase * (3.0f - 2.0f * phase);
    const glm::mat4 from = drawing ? (turning ? clear : seated) : (turning ? carried : clear);
    const glm::mat4 to = drawing ? (turning ? carried : clear) : (turning ? clear : seated);
    const glm::vec3 pivot = drawing && turning ? head : grip;
    const glm::mat4 at_pivot = glm::translate(glm::mat4(1.0f), pivot);
    const render_handled_prop moving{std::string(), std::nullopt, from * at_pivot, to * at_pivot, eased, 0.0f, 0.0f, 1.0f, {}};
    const glm::mat4 frame = handled_prop_frame(moving) * glm::translate(glm::mat4(1.0f), -pivot);
    // Change holds while turning; the head is held above the rim throughout
    // insertion and withdrawal, so the hand never follows the grip into the bag.
    const glm::vec3 grasp = drawing ? glm::mix(head, grip, turning ? eased : 0.0f)
                                    : glm::mix(grip, head, turning ? eased : 1.0f);
    return handled_club_pose{frame, glm::vec3(frame * glm::vec4(grasp, 1.0f))};
}

glm::mat4 handled_prop_frame(const render_handled_prop& prop) {
    const float t = glm::clamp(prop.t, 0.0f, 1.0f);
    const glm::quat from = glm::quat_cast(glm::mat3(prop.from));
    const glm::quat to = glm::quat_cast(glm::mat3(prop.to));
    glm::mat4 frame = glm::mat4_cast(glm::slerp(from, to, t));
    const glm::vec3 at = glm::mix(glm::vec3(prop.from[3]), glm::vec3(prop.to[3]), t) +
        world_up * (prop.arc * std::sin(glm::pi<float>() * t));
    frame[3] = glm::vec4(at, 1.0f);
    return frame;
}

void append_figure_gear(prop_batch& batch, const render_remote_avatar& figure, const float eye_height, const prop_catalog& props,
                        const scene_colors& colors, const float club_head_scale) {
    const glow_floors& glow = colors.glow;
    if (figure.dap) { append_dap_hand(batch, *figure.dap, colors.figures.skin, remote_tint(colors.figures, figure.player_id), false); }
    if (const prop_model* bag = find_model(props, figure.bag_model)) {
        const glm::mat4 frame = back_bag_frame(figure, eye_height, *bag);
        append_prop_model(batch, *bag, frame, glow, std::nullopt, bag_paint_color(colors.figures, figure.bag_paint));
        append_bag_clubs(batch, frame, *bag, figure.bag_clubs, props, glow);
    }
    if (figure.swing || figure.seated) {
        return;
    }
    if (const prop_model* club = find_model(props, figure.carried_club_model)) {
        append_club_model(batch, *club, carried_club_frame(figure, eye_height, *club, figure.carried_club_lean), figure.carried_club_loft_degrees, glow, club_head_scale);
    }
    // Spares fanned either side of it about the grip, as golfers carry two or three.
    for (std::size_t i = 0; i < figure.carried_spares.size(); ++i) {
        const render_bag_club& spare = figure.carried_spares[i];
        if (const prop_model* club = find_model(props, spare.model)) {
            const glm::mat4 frame = carried_club_frame(figure, eye_height, *club, spare.lean, carried_spare_fan(i));
            append_club_model(batch, *club, frame, spare.loft_degrees, glow, club_head_scale);
        }
    }
}
