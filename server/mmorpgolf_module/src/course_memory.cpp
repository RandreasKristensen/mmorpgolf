#include "course_memory.h"

namespace {
template <typename T> std::size_t storage(const std::vector<T>& values) {
    return values.capacity() * sizeof(T);
}
std::size_t storage(const std::string& text) { return text.capacity() + 1; }
std::size_t zones(const std::vector<material_zone>& values) {
    auto bytes = storage(values);
    for (const auto& value : values) {
        bytes += storage(value.outline) + storage(value.islands);
        for (const auto& island : value.islands) bytes += storage(island);
    }
    return bytes;
}
std::size_t trees(const std::vector<tree_instance>& values) {
    auto bytes = storage(values);
    for (const auto& value : values) bytes += storage(value.species);
    return bytes;
}
std::size_t fences(const std::vector<course_world_fence>& values) {
    auto bytes = storage(values);
    for (const auto& value : values) bytes += storage(value.poles);
    return bytes;
}
std::size_t anchors(const hub_anchors& value) {
    auto bytes = storage(value.pads) + storage(value.props);
    for (const auto& pad : value.pads) bytes += storage(pad.name);
    for (const auto& prop : value.props) bytes += storage(prop.model);
    return bytes;
}
std::size_t place(const place_definition& value) {
    return storage(value.id) + storage(value.name) + storage(value.world) +
        storage(value.backdrop.sky) + storage(value.backdrop.land);
}
std::size_t mesh(const terrain_mesh& value) {
    return storage(value.vertices) + storage(value.indices) +
        storage(value.spatial_index.cell_starts) + storage(value.spatial_index.cell_triangles);
}
std::size_t world(const course_world_definition& value) {
    auto bytes = storage(value.id) + storage(value.name) + storage(value.ground.heights) +
        storage(value.hole_starts) + zones(value.zones) + trees(value.trees) +
        fences(value.fences) + storage(value.cart_roads) + storage(value.collectibles);
    for (const auto& road : value.cart_roads) bytes += storage(road.polyline);
    for (const auto& item : value.collectibles) {
        bytes += storage(item.id) + storage(item.world_flag) + storage(item.requirement.skill_id) +
            storage(item.requirement.required_world_flag) + storage(item.requirement.required_completed_course_id) +
            storage(item.skill_rewards);
        for (const auto& reward : item.skill_rewards) bytes += storage(reward.skill_id);
    }
    if (value.hub) bytes += anchors(*value.hub);
    return bytes;
}
std::size_t area(const play_area& value) {
    auto bytes = storage(value.props) + storage(value.holes_outline) + trees(value.trees) + storage(value.holes) +
        zones(value.zones) + storage(value.zone_holes) + storage(value.water_levels) + mesh(value.ground) +
        mesh(value.material_overlay) + storage(value.tee_boxes) + storage(value.cart_paths) + storage(value.signs) +
        storage(value.way_signs) + fences(value.fences) + storage(value.floodlights) + storage(value.solids) +
        storage(value.solids_grid.cells) + storage(value.cups) + storage(value.surface.hole_starts) +
        storage(value.surface.hole_items) + storage(value.surface.zone_starts) + storage(value.surface.zone_items);
    for (const auto& prop : value.props) bytes += storage(prop.model);
    for (const auto& hole : value.holes) bytes += mesh(hole);
    for (const auto& path : value.cart_paths) bytes += storage(path.joints);
    for (const auto& sign : value.signs) bytes += storage(sign.line_of_play);
    for (const auto& sign : value.way_signs) {
        bytes += storage(sign.boards);
        for (const auto& board : sign.boards) bytes += storage(board.to_holes);
    }
    for (const auto& cell : value.solids_grid.cells) bytes += storage(cell);
    return bytes;
}
}
std::size_t server_course_bytes(const server_course& course) {
    auto bytes = sizeof(course) + place(course.course) + world(course.world) + storage(course.holes) + area(course.area);
    for (const auto& hole : course.holes) bytes += storage(hole.id) + storage(hole.name) + storage(hole.spline.control_points) +
        storage(hole.spline.bank) + zones(hole.material_zones) + trees(hole.trees);
    if (course.hub) {
        const auto& hub = *course.hub;
        bytes += place(hub) + storage(hub.tee_mats) + storage(hub.tee_strips) + storage(hub.floodlights) +
            storage(hub.targets) + storage(hub.practice_cups) + storage(hub.ambience) + anchors(hub.anchors);
        for (const auto& sound : hub.ambience) bytes += storage(sound.sound);
    }
    return bytes;
}
