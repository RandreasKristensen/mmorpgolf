#include "game/cart_toppling.h"

#include "game/movement_step.h"
#include "game/play_area.h"
#include "physics/body_collision.h"

namespace {
// The ground as the fall sees it, in metres.
ground_height_at ground_in_meters(const toppling_world& world) {
    const float unit = world.tuning.scale.meters_per_world_unit;
    return [&world, unit](const float x, const float z) {
        return terrain_height(world.area, glm::vec3(x / unit, 0.0f, z / unit), world.profile) * unit;
    };
}

cart_fall_shape shape_of(const toppling_world& world) {
    return cart_fall_shape_of(world.spec, world.tuning.cart.body_front, world.tuning.cart.body_back);
}

cart_pose pose_in_units(const cart_frame_pose& frame, const toppling_world& world) {
    return cart_pose{frame.origin / world.tuning.scale.meters_per_world_unit, frame.yaw, frame.orientation};
}
}

cart_pose lying_pose(const cart_fall_start& start, const toppling_world& world) {
    return pose_in_units(toppling_rest(start, world).frame, world);
}

cart_rest toppling_rest(const cart_fall_start& start, const toppling_world& world) {
    const float unit = world.tuning.scale.meters_per_world_unit;
    cart_fall_start meters = start;
    meters.origin *= unit;
    return cart_fall_rest(meters, shape_of(world), world.tuning.cart.fall, ground_in_meters(world));
}

bool cart_on_wheels(const cart_pose& pose, const toppling_world& world) {
    return !pose.lying || cart_frame_on_wheels(
        cart_frame_pose{pose.position * world.tuning.scale.meters_per_world_unit, *pose.lying, pose.yaw},
        shape_of(world), ground_in_meters(world));
}

cart_fall begin_toppling(const cart_fall_start& start, const toppling_world& world) {
    cart_fall_start meters = start;
    meters.origin *= world.tuning.scale.meters_per_world_unit;
    return begin_cart_fall(meters, shape_of(world), ground_in_meters(world));
}

cart_fall step_toppling(const cart_fall& fall, const toppling_world& world) {
    return step_cart_fall(fall, shape_of(world), world.tuning.cart.fall, ground_in_meters(world));
}

cart_pose toppling_pose(const cart_fall& fall, const toppling_world& world) {
    return pose_in_units(cart_fall_frame(fall, shape_of(world)), world);
}

cart_pose righted_pose(const cart_pose& lying, const play_area& area, const std::vector<solid>& others,
                       const game_tuning& tuning) {
    cart_pose upright = upright_over(lying, tuning.cart);
    upright.position = anchor_on_terrain(area, upright.position);
    const body_move moved = move_body(body_obstacles{area.solids, area.solids_grid, others, solid_mover::cart},
                                      cart_body(upright, tuning.cart), upright.position, upright.position);
    upright.position = anchor_on_terrain(area, moved.position);
    return upright;
}

glm::vec3 clear_of_cart(const glm::vec3& spot, const cart_pose& cart, const play_area& area, const game_tuning& tuning) {
    const std::vector<solid> lying = walker_obstacles({cart}, {}, {}, tuning);
    const player_tuning& player = tuning.player;
    const body_move moved = move_body(body_obstacles{area.solids, area.solids_grid, lying, solid_mover::walker},
                                      circle_body(player.body_radius, 0.0f, player.step_up), spot, spot);
    return glm::vec3(moved.position.x, terrain_height(area, moved.position), moved.position.z);
}
