#pragma once

// A penalty area's vertical column, independent of walkable bridges over
// it. Uses the same indexed zone query as the surface, without a new list.
#include "game/relief.h"

inline const material_zone* penalty_area_at(const play_area& area, const glm::vec3& point) {
    const auto zone = winning_zone_at(area.zones,area.surface,point);
    return zone && zone->material == terrain_material::water ? &area.zones[zone->index] : nullptr;
}

inline glm::vec3 relief_reference(const play_area& area, const relief_context& context, const glm::vec3& ball) {
    return context.crossed && penalty_area_at(area,ball) ? context.crossing : ball;
}
