#include "renderer/prop_frame.h"

#include "renderer/bag_batch.h"
#include "renderer/compass_pose.h"
#include "renderer/dap_pose.h"
#include "renderer/figure_arms.h"
#include "renderer/held_props.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/swing_club.h"
#include "renderer/swing_pose.h"
#include "renderer/water_reflection.h"
#include "game/model_kinds.h"

#include <optional>

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace {
const prop_model* find_prop(const prop_catalog& props, const std::string& id) {
    const auto found = props.find(id);
    return found != props.end() ? &found->second : nullptr;
}

int watch_arm(const render_remote_avatar& avatar) {
    return avatar.watch && avatar.watch->raised > 0.0f ? (avatar.watch->right ? 1 : 0) : -1;
}

// `eye`: read in first person from there (read_watch_frame); seen by others
// it is its own size on the wrist.
void append_watch(prop_batch& batch, const render_remote_avatar& avatar, const prop_catalog& props,
    const scene_colors& colors, const std::optional<glm::vec3>& eye) {
    const auto model = props.find(wristwatch_model);
    if (!avatar.watch || model == props.end()) { return; }
    const float magnification = model->second.number("first_person_magnification");
    const glm::mat4 frame = eye ? read_watch_frame(*avatar.watch, *eye, magnification) : avatar.watch->frame;
    append_prop_model(batch, model->second, frame, colors.glow);
    // The strap stays on the physical wrist; pulling its underside toward
    // the eye with the enlarged case makes it show through the forearm.
    append_watch_strap(batch, model->second, avatar.watch->frame, avatar.watch->wrist_radius);
    if (avatar.watch->raised > 0.0f) {
        append_watch_hand(batch, *avatar.watch, colors.figures.skin, remote_tint(colors.figures, avatar.player_id), false);
    }
}

void append_held_compass(prop_batch& batch, const render_remote_avatar& avatar, const prop_catalog& props,
    const scene_colors& colors) {
    if (const prop_model* compass = find_prop(props, compass_model); compass && compass_held_up(avatar)) {
        append_compass(batch, *avatar.compass, *compass, colors.glow, colors.figures.skin, remote_tint(colors.figures, avatar.player_id));
    }
}

// The hands at an avatar's arms' ends that nothing else holds (figure_arms.h).
void append_hands(prop_batch& batch, const render_remote_avatar& avatar, const scene_colors& colors) {
    for (const std::optional<dap_hand_pose>& hand : avatar.hands) {
        if (hand) { append_dap_hand(batch, *hand, colors.figures.skin, remote_tint(colors.figures, avatar.player_id), false); }
    }
}

// The club an avatar addresses or swings, and its hands on the grip.
void append_swing(prop_batch& batch, const render_remote_avatar& avatar, const render_data& data, const prop_catalog& props,
                  const scene_colors& colors) {
    if (avatar.swing) {
        if (const prop_model* club = find_prop(props, avatar.swing->club_model)) {
            append_swing_club(batch, *avatar.swing, data.ball_visual_radius_meters, *club, colors.glow);
            append_swing_hands(batch, swing_arms_at(avatar.position, avatar.yaw, *avatar.swing,
                data.avatar_eye_height * avatar.scale, data.ball_visual_radius_meters), colors.figures.skin,
                remote_tint(colors.figures, avatar.player_id), false, watch_arm(avatar));
        }
    }
}

// What an avatar swings and holds, drawn in front of or beside it.
void append_in_hand(prop_batch& batch, const render_remote_avatar& avatar, const render_data& data, const prop_catalog& props,
                    const scene_colors& colors) {
    append_swing(batch, avatar, data, props, colors);
    if (const std::optional<prop_holder> holder = remote_prop_holder(avatar, data.avatar_eye_height * avatar.scale, props)) {
        append_held_props(batch, *holder, colors.glow, data.weather.surface_wind);
    }
    append_watch(batch, avatar, props, colors, std::nullopt);
    append_held_compass(batch, avatar, props, colors);
    append_hands(batch, avatar, colors);
}
}

void prop_frame::close(const group finished) {
    for (const bool blended : {false, true}) {
        for (const prop_mesh mesh : all_prop_meshes) {
            ends_[finished][blended ? 1 : 0][static_cast<std::size_t>(mesh)] = batch_.instances(blended, mesh).size();
        }
    }
}

void prop_frame::build(const render_data& data, const prop_catalog& props, const scene_colors& colors, const float door_progress) {
    batch_.clear();
    mirror_ = nearest_cart_mirror(data.carts, props, data.camera_position);
    if (mirror_) {
        const render_cart& cart = data.carts[mirror_->cart];
        append_mirror_glass(batch_, cart, props.at(cart.model));
    }
    close(mirror_glass);
    append_carts_and_bags(batch_, data, props, colors, mirror_ ? std::optional<std::size_t>(mirror_->cart) : std::nullopt);
    if (const auto model = props.find(wristwatch_model); model != props.end()) {
        for (const auto& body : data.lying_bodies) {
            if (body.watch) {
                append_prop_model(batch_, model->second, *body.watch, colors.glow);
                append_watch_strap(batch_, model->second, *body.watch, body.watch_wrist_radius);
            }
        }
    }
    close(carts);
    for (const render_remote_avatar& avatar : data.remote_avatars) {
        append_figure_gear(batch_, avatar, data.avatar_eye_height * avatar.scale, props, colors, data.club_head_scale);
    }
    close(others_gear);
    if (data.world_props) { append_bus_doors(batch_, *data.world_props, props, colors.glow, door_progress); }
    close(doors);
    for (const render_remote_avatar& avatar : data.remote_avatars) {
        append_in_hand(batch_, avatar, data, props, colors);
    }
    close(others_held);
    // My view alone: my watch as I read it and my hands. My body is the figure
    // everyone sees (world_marker_batch's my_body), so its arms are not drawn here.
    if (data.my_figure) {
        append_watch(batch_, *data.my_figure, props, colors, data.camera_position);
        append_held_compass(batch_, *data.my_figure, props, colors);
        append_hands(batch_, *data.my_figure, colors);
    }
    close(mine_in_view);
    // Every view: my figure's gear and the club over my ball, as anyone's.
    if (data.my_figure) {
        append_figure_gear(batch_, *data.my_figure, data.avatar_eye_height * data.my_figure->scale, props, colors, data.club_head_scale);
        append_swing(batch_, *data.my_figure, data, props, colors);
    }
    close(mine_gear);
    // Mirrors and shadows: what I smoke and drink as others see it, and my watch at its size.
    if (data.my_figure) {
        const render_remote_avatar mirrored = mirrored_figure(data);
        if (const std::optional<prop_holder> holder = remote_prop_holder(mirrored, data.avatar_eye_height * mirrored.scale, props)) {
            append_held_props(batch_, *holder, colors.glow, data.weather.surface_wind);
        }
        append_watch(batch_, mirrored, props, colors, std::nullopt);
        append_held_compass(batch_, mirrored, props, colors);
        append_hands(batch_, mirrored, colors);
    }
    close(mine_in_mirror);
}

prop_ranges prop_frame::glass_ranges() const {
    prop_ranges out;
    for (std::size_t mesh = 0; mesh < prop_mesh_count; ++mesh) {
        const prop_range range = span(mirror_glass, mirror_glass, false, mesh);
        if (range.count > 0) { out[mesh] = prop_runs{{range, prop_range{}}, 1}; }
    }
    return out;
}

prop_range prop_frame::span(const group first, const group last, const bool blended, const std::size_t mesh) const {
    const std::size_t list = blended ? 1 : 0;
    const std::size_t from = first == 0 ? 0 : ends_[first - 1][list][mesh];
    return prop_range{from, ends_[last][list][mesh] - from};
}

prop_ranges prop_frame::ranges(const prop_view view, const bool blended) const {
    prop_ranges out;
    for (std::size_t mesh = 0; mesh < prop_mesh_count; ++mesh) {
        const auto add = [&](const prop_range range) {
            if (range.count > 0) { out[mesh].run[static_cast<std::size_t>(out[mesh].count++)] = range; }
        };
        switch (view) {
        case prop_view::scene:
            add(span(carts, mine_gear, blended, mesh));
            break;
        case prop_view::mirror:
        case prop_view::sun_shadow:
            add(span(mirror_glass, others_held, blended, mesh));
            add(span(mine_gear, mine_in_mirror, blended, mesh));
            break;
        case prop_view::cart_mirror:
            add(span(carts, others_held, blended, mesh));
            add(span(mine_gear, mine_in_mirror, blended, mesh));
            break;
        }
    }
    return out;
}
