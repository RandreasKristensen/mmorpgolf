#include "core/render_frame.h"
#include "core/render_marks.h"

#include "core/hud_frame.h"
#include "core/render_bodies.h"
#include "core/render_gear.h"
#include "core/render_held.h"
#include "core/render_online.h"
#include "core/render_putting.h"
#include "core/watch_frame.h"

#include <glm/trigonometric.hpp>
#include "game/address_play.h"
#include "game/relief_play.h"
#include "game/penalty_area.h"
#include "game/boarding.h"
#include "game/area_solids.h"
#include "game/flag_play.h"

#include "game/golf_bag.h"
#include "game/carried_clubs.h"
#include "game/cart_push.h"
#include "game/interactables.h"
#include "game/loose_shots.h"
#include "game/left_club_play.h"
#include "game/remote_players.h"
#include "game/hub_flow.h"
#include "core/tee_book.h"
#include "game/mode_dispatch.h"
#include "game/net_types.h"
#include "game/play_area.h"
#include "game/progress_rules.h"
#include "game/rangefinder.h"
#include "game/gear_paint.h"
#include "game/golf_cart.h"
#include "game/group_round.h"
#include "game/scorecard.h"
#include "game/seated_body.h"
#include "game/shot_ability.h"
#include "game/shot_number.h"
#include "game/shot_setup.h"
#include "game/shot_simulation.h"
#include "game/swing.h"
#include "game/text_ids.h"
#include "game/vignette_strength.h"
#include "game/weather.h"
#include "game/watch_action.h"
#include "physics/flight_model.h"
#include "physics/vector_math.h"
#include "renderer/cart_batch.h"
#include "renderer/dap_pose.h"
#include "renderer/figure_shape.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/swing_club.h"
#include "renderer/world_marker_batch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

namespace {
// Watching from the held address eye, with the shared head direction.
camera_view follow_view(const game_state& game, const float fov_degrees) {
    const camera_tuning& camera = game.tuning.camera;
    camera_view view;
    view.position = first_person_eye(game);
    view.target = view.position + first_person_look(game) * camera.walking_look_distance;
    view.fov_degrees = fov_degrees;
    return view;
}

// The model of item `id`, empty for no such item.
std::string item_model(const game_state& game, const std::string& id) {
    const item_definition* item = game.items.find(id);
    return item != nullptr ? item->model : std::string();
}

std::optional<render_item_use> shown_use(const game_state& game, const std::optional<item_use_shown>& use) {
    return use ? std::optional<render_item_use>(render_item_use{item_model(game, use->item), use->elapsed}) : std::nullopt;
}

// My figure as others see me, stood to my setup holding the club while I
// address my ball, else carrying it, my bag on my back when it is there.
render_remote_avatar my_figure(const game_state& game, const render_data& data, const prop_catalog& props) {
    render_remote_avatar me;
    me.position = game.player.position;
    me.yaw = game.player.yaw;
    me.left_handed = game.hand == handedness::left;
    me.player_id = shirt_id_of(game, 0);
    me.scale = my_golfer_scale(game);
    me.crouch = game.crouch;
    me.seated = game.ride && !game.ride->step;
    me.at_wheel = me.seated && game.ride->seat == cart_seat::driver;
    me.hand_off_wheel = me.at_wheel ? game.ride->hand_off_wheel : 0.0f;
    if (me.seated) {
        me.seat_cart = game.ride->owner;
        me.seat = game.ride->seat;
        me.sitting = posture_seated(me.scale, game.tuning);
        me.look_back = seat_look_pose_at(game.ride->look, game.tuning.cart.look_back);
        me.head_yaw = game.look.head_yaw;
    }
    me.swing = data.my_club;
    if (!me.swing && game.address.follow_elapsed) {
        const club_definition* struck = find_club(game.clubs, game.address.setup.club_id);
        if (struck != nullptr) {
            const swing_tempo tempo = swing_tempo_for(*struck, game.tuning.swing);
            {
                const float raise = swing_club_raise(swing_impact_seconds(tempo) + *game.address.follow_elapsed,
                                                     game.address.setup.backswing, tempo);
                me.swing = club_pose_at(game, game.address.setup, raise, me.scale, struck->model, props);
            }
        }
    }
    if (me.swing) {
        me.yaw = address_facing_yaw(game.address.setup);
        const address_feet feet = my_address_feet(game);
        me.stance_feet = std::array<glm::vec3, 2>{feet.lead_foot, feet.trail_foot};
    } else if (const club_definition* club = club_in_hand(game)) {
        if (game.address.posture > 0.0f && !game.ride) {
            const shot_body body = body_after_shot(game);
            me.yaw = body.yaw;
            me.stoop = body.bend_radians;
        }
        me.carried_club_model = club->model;
        me.carried_club_loft_degrees = club->spec.static_loft_degrees;
        for (const std::string& id : game.carried_clubs) {
            const club_definition* spare = id != club->id ? find_club(game.clubs, id) : nullptr;
            if (spare != nullptr) { me.carried_spares.push_back(render_bag_club{spare->model, spare->spec.static_loft_degrees, 0, 1, 0.0f}); }
        }
    }
    if (const std::optional<glm::vec3> pushed = righting_point(game, 0, game.player.position)) {
        pose_for_push(me, *pushed, holder_lift(game, 0), held_cart(game, 0).value_or(0), true,
                      game.righting ? game.righting->elapsed : figure_push_settle_seconds);
    } else if (const std::optional<float> braced = braced_seconds(game)) {
        pose_for_push(me, game.cart.pose.position, 1.0f, 0, false, *braced);
    }
    if (bag_on_back(game)) {
        me.bag_model = bag_model_of(game, 0);
        me.bag_paint = gear_paint_of(game, 0);
        me.bag_clubs = bag_clubs_of(game, 0);
    }
    pose_care_work(me, game);
    return me;
}

// Every hole's pin but the one my ball is in play on, which is drawn as `pin_position`.
void add_other_pin_markers(render_data& data, const game_state& game) {
    const std::vector<glm::vec3>& all = game.static_anchors.pins;
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (!ball_in_play(game) || i != game.ball->hole) {
            data.pin_markers.push_back(all[i]);
            data.pin_marker_heights.push_back(pin_height_meters(game, i));
        }
    }
}

// What the course map shows: its title (the course, and online my room), the
// ground printed on it, the course's holes, each numbered along its line of
// play, with its tee box.
void add_course_map(render_data& data, const game_state& game, const text_assets& text, const course_map_sheet* sheet) {
    data.course_map_outline = game.area.holes_outline;
    data.course_map = sheet;
    data.map_meters_per_unit = game.tuning.scale.meters_per_world_unit;
    if (!bag_on_back(game)) {
        data.map_bag_position = bag_position(game);
    }
    for (const lying_club& lying : clubs_lying_here(game)) {
        if (lying.owner != 0) { continue; }
        const club_definition* club = find_club(game.clubs, lying.club.club_id);
        const pixel_icon* icon = club ? find_pixel_icon(game.icons, club->club_class) : nullptr;
        if (icon) { data.map_left_clubs.push_back({lying.club.position, *icon}); }
    }
    data.map_course_name = game.place.name;
    if (is_online(game) && game.online.room) {
        data.map_room_label = format_text(text, text_course_map_room, {{"room", std::to_string(game.online.room->room_id)}});
    }
    const std::vector<hole_sign_text> texts = hole_sign_texts(game);
    for (std::size_t i = 0; i < game.area.signs.size() && i < texts.size(); ++i) {
        const hole_sign& sign = game.area.signs[i];
        if (sign.line_of_play.empty()) {
            continue;
        }
        const tee_box* box = hole_tee_box(game.area.tee_boxes, sign.area_hole);
        data.map_holes.push_back(render_map_hole{
            format_text(text, text_course_map_hole_number, {{"hole", std::to_string(texts[i].number)}}), sign.line_of_play,
            box != nullptr ? std::optional<tee_box>(*box) : std::nullopt});
    }
}

// Standing over my ball: my club at it and my shoes on the ground (the
// HUD's part is core/hud_frame.h).
void add_address(render_data& data, const game_state& game, const club_definition& club, const prop_catalog& props) {
    const address_state& address = game.address;
    const float takeback_seconds = is_online(game) && address.meter_elapsed
        ? std::max(0.0f, server_seconds_between(address.swing_started_at, game.online.server_now))
        : address.meter_elapsed.value_or(0.0f);
    const float raise = address.meter_elapsed
        ? swing_meter_at(takeback_seconds, address.setup.backswing, game.tuning.swing)
        : address.swing_elapsed
        ? swing_club_raise(*address.swing_elapsed, address.setup.backswing, swing_tempo_for(club, game.tuning.swing))
        : 0.0f;
    data.my_club = club_pose_at(game, address.setup, raise, my_golfer_scale(game), club.model, props);
    const auto model = props.find(club.model);
    if (club.club_class != "putter" || !data.my_club || address.swing_elapsed || model == props.end()) {
        return;
    }
    // The putter head's way back for a backswing, along the line behind the ball.
    const glm::vec3 back = -yaw_direction(address.setup.aim_angle);
    const float radius = game.tuning.scale.ball_visual_radius_meters;
    const glm::vec3 face = model->second.point("face");
    const auto head_at = [&](const float backswing) {
        render_club_pose pose = *data.my_club;
        pose.raise = backswing;
        return glm::vec3(swing_club_frame(pose, radius, model->second) * glm::vec4(face, 1.0f));
    };
    const glm::vec3 rest = head_at(0.0f);
    const auto head_back = [&](const float backswing) { return glm::dot(head_at(backswing) - rest, back); };
    const float longest = head_back(setup_limits_for(club, game.tuning.setup).backswing_max);
    if (longest <= 0.0f) {
        return;
    }
    constexpr int track_steps = 24;
    render_putt_meter meter;
    for (int i = 0; i <= track_steps; ++i) {
        glm::vec3 point = address.setup.ball_start + back * (longest * static_cast<float>(i) / static_cast<float>(track_steps));
        point.y = terrain_height(game.area, point);
        meter.track.push_back(point);
    }
    meter.dialled = std::clamp(head_back(address.setup.backswing) / longest, 0.0f, 1.0f);
    data.putt_meter = meter;
}

void add_collectibles(render_data& data, const game_state& game) {
    const static_anchor_cache& anchors = game.static_anchors;
    const std::vector<course_world_collectible>& collectibles = game.world.collectibles;
    for (std::size_t i = 0; i < collectibles.size() && i < anchors.collectibles.size(); ++i) {
        if (collectible_available(active_progress(game), collectibles[i], game.skills)) {
            data.collectibles.push_back(render_collectible{anchors.collectibles[i], static_cast<std::uint32_t>(i)});
        }
    }
}
}

camera_rig active_camera_rig(const game_state& game) {
    if (game.address.posture > 0.0f) { return camera_rig::following_shot; }
    switch (game.mode) {
    case game_mode::walking:
        return camera_rig::walking;
    case game_mode::addressing:
        return camera_rig::addressing;
    case game_mode::following_shot:
        return camera_rig::following_shot;
    }
    return camera_rig::walking;
}

static camera_view base_camera_view(const game_state& game, const float fov_degrees) {
    const camera_tuning& camera = game.tuning.camera;
    switch (active_camera_rig(game)) {
    case camera_rig::walking: {
        camera_view view;
        view.position = first_person_eye(game);
        view.target = view.position + first_person_look(game) * camera.walking_look_distance;
        view.fov_degrees = fov_degrees;
        return view;
    }
    case camera_rig::addressing: {
        const eye_view eye = my_address_eye(game);
        camera_view view;
        view.position = eye.position;
        view.target = eye.position + eye.direction * camera.walking_look_distance;
        view.fov_degrees = fov_degrees;
        return view;
    }
    case camera_rig::following_shot:
        return follow_view(game, fov_degrees);
    }
    return camera_view{};
}

camera_view looking_into_bag(camera_view view, const glm::vec3& clubs, const float ease, const game_state& game) {
    const float distance = glm::length(view.target - view.position);
    const glm::vec3 ahead = safe_normalize(view.target - view.position, yaw_direction(view_yaw(game)));
    const glm::vec3 at = safe_normalize(clubs - view.position, ahead);
    view.target = view.position + safe_normalize(glm::mix(ahead, at, ease), ahead) * distance;
    return view;
}

camera_view live_camera_view(const game_state& game, const float fov_degrees) {
    camera_view view = base_camera_view(game, fov_degrees);
    // Looking into my bag: the view eases to its clubs (game/bag_view.h);
    // make_render_data aims it at their heads as drawn, this at the bag.
    if (const float ease = bag_view_ease(game); ease > 0.0f) {
        return looking_into_bag(view, bag_position(game) + world_up * game.tuning.player.bag_view.look_height, ease, game);
    }
    const glm::vec3 direction = safe_normalize(view.target - view.position, yaw_direction(view_yaw(game)));
    const float distance = glm::length(view.target - view.position);
    // Reading the watch or the compass tilts the view down to it.
    const float tilt = std::max(my_watch_raise(game) * game.tuning.player.watch.view_tilt_radians,
                                my_compass_raise(game) * game.tuning.player.compass.view_tilt_radians);
    const float pitch = std::max(std::asin(std::clamp(direction.y, -1.0f, 1.0f)) - tilt, -steepest_view_radians);
    const glm::vec3 level = safe_normalize(horizontal(direction), yaw_direction(view_yaw(game)));
    view.target = view.position + (level * std::cos(pitch) + world_up * std::sin(pitch)) * distance;
    return view;
}

glm::vec3 drawn_ball_center(const glm::vec3& physics_center, const world_scale_tuning& scale) {
    return physics_center +
        world_up * ((scale.ball_visual_radius_meters - scale.ball_physics_radius_meters) / scale.meters_per_world_unit);
}

glm::vec3 drawn_ball_center(const glm::vec3& physics_center, const world_scale_tuning& scale, const std::vector<cup>& cups) {
    glm::vec3 drawn = drawn_ball_center(physics_center, scale);
    const float radius = scale.ball_visual_radius_meters / scale.meters_per_world_unit;
    for (const cup& hole : cups) {
        const glm::vec3 off = horizontal(drawn - hole.centre);
        const float reach = glm::length(off);
        if (reach >= hole.radius) {
            continue;
        }
        // How wide the drawn ball is where the rim cuts it.
        const float sunk = std::clamp(hole.centre.y - (drawn.y - radius), 0.0f, radius);
        const float room = hole.radius - std::sqrt(sunk * (2.0f * radius - sunk));
        if (reach > room) {
            drawn -= off * (1.0f - room / reach);
        }
        break;
    }
    return drawn;
}

void add_flight_line(render_data& data, const flight_line& line, const flight_path_tuning& tuning, const std::size_t colour) {
    if (line.points.size() >= 2) {
        const glm::vec3 color = tuning.colors[std::min(colour, tuning.colors.size() - 1)];
        data.flight_lines.push_back(render_flight_line{line.points, color, flight_line_alpha(line, tuning)});
    }
}

std::vector<hole_sign_text> hole_sign_texts(const game_state& game) {
    std::vector<hole_sign_text> texts;
    for (const hole_sign& sign : game.area.signs) {
        const int par = sign.area_hole < game.course_holes.size() ? game.course_holes[sign.area_hole].par : 0;
        const int meters = rounded_rangefinder_meters(sign.length * game.tuning.scale.meters_per_world_unit);
        texts.push_back(hole_sign_text{static_cast<int>(sign.area_hole) + 1, par, meters, false});
    }
    return texts;
}

render_data make_render_data(const game_state& game,
                             const text_assets& text,
                             const skill_catalog& skills,
                             const render_meshes& meshes,
                             const prop_catalog& props,
                             const float fov_degrees,
                             const bool interact_prompt,
                             cart_fit_memo* cart_fits,
                             const std::vector<cart_in_world>& scripted_carts) {
    cart_fit_memo once;
    cart_fit_memo& fits = cart_fits != nullptr ? *cart_fits : once;
    render_data data;
    const camera_view view = live_camera_view(game, fov_degrees);
    data.camera_position = view.position;
    data.camera_target = view.target;
    data.camera_fov_degrees = view.fov_degrees;
    data.viewmodel_fov_degrees = game.tuning.camera.viewmodel_fov_degrees;

    data.grass = meshes.grass;
    data.terrain_mesh = meshes.terrain;
    data.material_overlay_mesh = meshes.material_overlay;
    data.hole_signs = meshes.hole_signs;
    data.fences = meshes.fences;
    data.floodlights = meshes.floodlights;
    data.water = meshes.water;
    data.backdrop = &game.place.backdrop;
    data.trees = &game.static_anchors.trees;
    const float day = static_cast<float>(game.world.day_of_year);
    for (const tree_species& species : game.tuning.trees.species) {
        render_tree_species shown{species.name, foliage_share(species, day), turned_share(species, day), fresh_share(species, day),
                                  withered_share(game.tuning.trees, species, day)};
        shown.falling = leaves_falling(game.tuning.trees, species, day, &shown.falling_withered);
        data.tree_species.push_back(shown);
    }
    data.trees_revision = game.static_anchors.revision;
    data.area_center = game.area.center;
    data.area_extent = game.area.extent;

    const world_scale_tuning& scale = game.tuning.scale;
    data.player_position = game.player.position;
    data.ball_visual_radius_meters = scale.ball_visual_radius_meters;
    data.club_head_scale = club_head_scale(scale);
    data.cup_radius_meters = game.tuning.cup.radius_meters * game.tuning.cup.leniency;
    data.cup_depth_meters = game.tuning.cup.depth_meters;
    data.pin_visual_height_meters = scale.pin_visual_height_meters;
    data.flagstick_radius_meters = game.tuning.cup.flagstick_radius_meters;
    data.show_ball = game.ball.has_value();
    data.show_hole = ball_in_play(game) && game.ball->hole.has_value();
    if (game.ball) {
        data.ball_position = drawn_ball_center(game.ball->position, scale, game.area.cups);
        if (game.ball->hole) {
            data.tee_position = tee_anchor_position(game, *game.ball->hole);
            data.pin_position = pin_anchor_position(game, *game.ball->hole);
        }
    }
    for (const spare_ball& spare : game.spare_balls) {
        if (!spare_in_flight(game, spare)) {
            data.remote_balls.push_back(render_remote_ball{drawn_ball_center(spare.position, scale, game.area.cups), 0});
        }
    }
    // Balls finishing their shots as spares (game/loose_shots.h), traced as they were.
    for (const remote_shot& loose : game.loose_shots) {
        const std::uint64_t account = loose.source ? loose.source->account_id : 0;
        const bool mine = !loose.source || account == game.online.account_id;
        if (remote_shot_playing(loose)) {
            data.remote_balls.push_back(
                render_remote_ball{drawn_ball_center(remote_shot_position(loose), scale, game.area.cups), account});
        }
        add_flight_line(data, loose.trail, game.tuning.flight_path, mine ? game.tracer_colour : 0);
    }
    data.tee_boxes = &game.area.tee_boxes;
    data.world_props = &game.area.props;
    data.bus_doors_open = bus_doors_open(game);
    data.bus_doors_settled = !is_online(game) || game.online.server_now != 0;
    add_other_pin_markers(data, game);
    const std::vector<bool> flags_in = flags_in_of(game.flags_out, game.area.cups.size());
    for (std::size_t i = 0; i < flags_in.size() && i < game.static_anchors.pins.size(); ++i) {
        if (!flags_in[i]) {
            data.flags_out.push_back(game.static_anchors.pins[i]);
        }
    }
    for (const flag_out& flag : game.flags_out) {
        if (!flag.carrier) {
            // Drawn along the ground to its tip, so a rising green never buries the far end.
            glm::vec3 tip = lying_flag_tip(flag, game.area.cups, game.tuning);
            tip.y = terrain_height(game.area, tip);
            data.lying_flags.emplace_back(flag.foot, tip);
        } else if (const std::optional<carried_flag> held = carried_flag_at(game, *flag.carrier, pin_height_meters(game, flag.hole))) {
            if (held->upright) {
                data.carried_flags.emplace_back(held->foot, pin_height_meters(game, flag.hole));
            }
        }
    }
    add_collectibles(data, game);
    add_ground_marks(data, game);

    const club_definition* club = club_in_hand(game);
    if (game.mode == game_mode::addressing && game.ball && club != nullptr) {
        add_address(data, game, *club, props);
    }

    add_flight_line(data, game.my_flight_line, game.tuning.flight_path, game.tracer_colour);
    if (game.relief && game.ball) {
        const auto chosen = selected_relief(game);
        const glm::vec3 point = chosen ? chosen->position : game.relief->drop;
        flight_line marker;
        constexpr int segments = 48;
        const float radius = game.relief->choice == relief_kind::lateral ? 2.0f * relief_club_length(game)
            : game.tuning.player.body_radius;
        const glm::vec3 centre = game.relief->choice == relief_kind::lateral
            ? relief_reference(game.area,game.ball->relief,game.ball->position) : point;
        for (int i = 0; i <= segments; ++i) {
            const float angle = static_cast<float>(i) / segments * glm::two_pi<float>();
            glm::vec3 edge = centre + yaw_direction(angle) * radius;
            edge.y = terrain_height(game.area, edge) + game.tuning.scale.ball_physics_radius_meters / game.tuning.scale.meters_per_world_unit;
            marker.points.push_back(edge);
        }
        add_flight_line(data, marker, game.tuning.flight_path, game.tracer_colour);
    }
    data.flight_path_width_share = game.tuning.flight_path.width_share;

    data.avatar_eye_height = game.tuning.camera.walking_eye_height;
    data.my_figure = my_figure(game, data, props);
    add_carts_and_bags(data, game, props, data.my_figure ? &*data.my_figure : nullptr, fits, scripted_carts);
    // Looking into my bag: the eyes ease to one framing of it, out on its
    // strap side and above its mouth, looking down at its heads, wherever I
    // stood when I opened it.
    // Checking the watch temporarily returns to my eyes; releasing it eases
    // back into the still-open bag without changing the highlight or swap mark.
    if (const float ease = bag_view_ease(game) * (1.0f - my_watch_raise(game)); ease > 0.0f && !data.bag_heads.empty()) {
        glm::vec3 middle(0.0f);
        for (const auto& head : data.bag_heads) { middle += head.second; }
        middle /= static_cast<float>(data.bag_heads.size());
        const bag_view_tuning& framing = game.tuning.player.bag_view;
        const float unit = game.tuning.scale.meters_per_world_unit;
        const glm::vec3 out = safe_normalize(horizontal(data.bag_strap_side), -yaw_direction(view_yaw(game)));
        const glm::vec3 eye = data.bag_mouth + out * (framing.frame_back_meters / unit) + world_up * (framing.frame_above_meters / unit);
        const camera_view live = base_camera_view(game, fov_degrees);
        data.camera_position = glm::mix(live.position, eye, ease);
        data.camera_target = glm::mix(live.target, middle, ease);
    }
    data.smoking = shown_use(game, game.smoking);
    data.drinking = shown_use(game, game.drinking);

    add_hud(data, game, text, skills, interact_prompt);
    data.show_course_map = game.course_map_active;
    data.course_map_zoom = game.course_map_view.zoom;
    data.course_map_focus = game.course_map_view.focus;
    if (data.show_course_map) {
        add_course_map(data, game, text, meshes.course_map);
    }
    add_putting_read(data, game, text);
    add_lying_bodies(data, game);
    add_online_render_data(data, game, text, props, fits);
    hold_wheels(data, props, golfer_hand_size(game.tuning));
    reach_seat_backs(data, props);
    grip_cart_roofs(data, props);
    // Lifting or pushing a cart my eyes go down and forward with my figure.
    if (data.my_figure) {
        const eye_pose pushing =
            push_eyes(*data.my_figure, data.avatar_eye_height * data.my_figure->scale, data.camera_position, data.camera_target);
        const eye_pose eyes = care_eyes(*data.my_figure, game, pushing.position, pushing.target);
        data.camera_position = eyes.position;
        data.camera_target = eyes.target;
        lean_carried_clubs(*data.my_figure, game, props, fits);
    }
    for (render_remote_avatar& figure : data.remote_avatars) {
        lean_carried_clubs(figure, game, props, fits);
    }
    close_hands(data, game);
    add_watches(data, game);
    add_held(data, game);
    return data;
}
