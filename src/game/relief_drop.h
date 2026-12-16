#pragma once

// A legal drop released from the standard simulation golfer's knee, through
// the existing ball simulation. Two failed drops place at the second contact
// point (Rule 14.3c); replay from a tee or green is placed directly.
#include "game/relief.h"
#include "game/penalty_area.h"
#include "game/address_view.h"
#include "game/body_shape.h"
#include "physics/vector_math.h"
#include <algorithm>

inline std::optional<relief_result> settled_relief(const play_area& area, const relief_context& context,
    const glm::vec3& ball, const glm::vec3& pin, const ball_kind kind, const relief_kind choice,
    const glm::vec3& point, const float club_length, const game_tuning& tuning, const float green_stimp) {
    const auto placed = resolve_relief(area, context, ball, pin, kind, choice, point, club_length, tuning);
    if (!placed || placed->teed || (choice == relief_kind::replay && sample_area(area,context.previous).material == terrain_material::green)) {
        return placed;
    }
    const float radius = tuning.scale.ball_physics_radius_meters / tuning.scale.meters_per_world_unit;
    // The standing rig's knee is halfway from foot to hip. As with shot
    // footprints, simulation uses the standard body regardless of visual height.
    const float knee = standard_height_meters(tuning) * figure_hip_height * 0.5f / tuning.scale.meters_per_world_unit;
    const ball_state released{placed->position + world_up * knee, radius, {}, {}};
    const shot_course course{area, {{},area.cups.size()}, {}, 0.0f, green_stimp, {}, std::nullopt, 0, true};
    const auto same_area = [&](const glm::vec3& at, const glm::vec3& reference) {
        const auto from = sample_area(area,reference).material;
        const auto to = sample_area(area,at).material;
        if (from == terrain_material::bunker) {
            return std::any_of(area.zones.begin(),area.zones.end(),[&](const material_zone& zone) {
                return zone.type == material_zone_type::bunker && zone_contains(zone,reference) && zone_contains(zone,at);
            });
        }
        if (from == terrain_material::green) { return to == terrain_material::green; }
        return !penalty_area_at(area,at) && to != terrain_material::bunker && to != terrain_material::green;
    };
    const glm::vec3 reference = relief_reference(area,context,ball);
    for (int attempt = 0; attempt < 2; ++attempt) {
        const shot_result drop = simulate_ball(released,course,tuning);
        const glm::vec3 rest = drop.rest_position;
        bool legal = !drop.lost && !drop.holed && same_area(rest,placed->position);
        if (choice == relief_kind::lateral) {
            legal = legal && resolve_relief(area,context,ball,pin,kind,choice,rest,club_length,tuning).has_value();
        } else {
            const glm::vec3 original = choice == relief_kind::replay ? context.previous : reference;
            legal = legal && horizontal_distance(rest,placed->position) <= club_length &&
                horizontal_distance(rest,pin) >= horizontal_distance(original,pin) && !penalty_area_at(area,rest);
            if (choice == relief_kind::replay) { legal = legal && same_area(rest,context.previous); }
            else if (choice == relief_kind::back_on_line && sample_area(area,ball).material == terrain_material::bunker) {
                legal = legal && same_area(rest,ball);
            } else if (choice == relief_kind::bunker_outside) {
                legal = legal && sample_area(area,rest).material != terrain_material::bunker;
            }
        }
        if (legal) { auto settled = *placed; settled.position = rest; return settled; }
    }
    return placed;
}
