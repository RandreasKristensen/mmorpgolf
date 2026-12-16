#include "game/relief.h"
#include "game/penalty_area.h"
#include "physics/vector_math.h"
#include <algorithm>
#include <cmath>

namespace {
bool bunker_at(const play_area& area, const glm::vec3& p) {
    return sample_area(area, p).material == terrain_material::bunker;
}
}

relief_context relief_after_shot(const play_area& area, const shot_setup& setup, const shot_result& result, const bool teed) {
    relief_context context;
    context.available = true;
    context.previous = setup.ball_start;
    context.previous_teed = teed;
    context.required = result.lost;
    // Last entry, including a ricochet that leaves and re-enters the water.
    for (std::size_t i = 1; i < result.trajectory.size(); ++i) {
        const glm::vec3 from = result.trajectory[i - 1];
        const glm::vec3 to = result.trajectory[i];
        if (!penalty_area_at(area, from) && penalty_area_at(area, to)) {
            float low = 0.0f, high = 1.0f;
            for (int step = 0; step < 24; ++step) {
                const float mid = (low + high) * 0.5f;
                (penalty_area_at(area, glm::mix(from, to, mid)) ? high : low) = mid;
            }
            context.crossing = glm::mix(from, to, high);
            context.crossed = true;
        }
    }
    return context;
}

std::optional<relief_result> resolve_relief(const play_area& area, const relief_context& context,
    const glm::vec3& ball, const glm::vec3& pin, const ball_kind kind, const relief_kind choice,
    const glm::vec3& drop, const float club_length, const game_tuning& tuning) {
    if (!context.available || !std::isfinite(drop.x) || !std::isfinite(drop.y) || !std::isfinite(drop.z) ||
        !(club_length > 0.0f)) { return std::nullopt; }
    if (choice != relief_kind::replay && area.extent > 0.0f &&
        (std::abs(drop.x - area.center.x) > area.extent || std::abs(drop.z - area.center.z) > area.extent)) {
        return std::nullopt;
    }
    const bool practice = kind != ball_kind::scored;
    const float radius = tuning.scale.ball_physics_radius_meters / tuning.scale.meters_per_world_unit;
    if (choice == relief_kind::replay) {
        const bool still_on_tee = context.previous_teed && !context.required && std::any_of(area.tee_boxes.begin(), area.tee_boxes.end(),
            [&](const tee_box& tee) {
                const glm::vec3 offset = horizontal(ball - tee.center);
                const float along = glm::dot(offset, tee.down_hole);
                return on_tee_box(tee, context.previous) && along <= 0.0001f && along >= -2.0f * club_length &&
                    std::abs(glm::dot(offset, yaw_left(tee.down_hole))) <= tee.half_width;
            });
        return relief_result{resting_ball_position(area, context.previous, radius), practice || still_on_tee ? 0 : 1, context.previous_teed};
    }
    const material_zone* water = penalty_area_at(area, ball);
    const bool penalty_area = water != nullptr;
    if (context.required && (!penalty_area || !context.crossed)) { return std::nullopt; }
    const glm::vec3 reference = penalty_area ? context.crossing : ball;
    if (penalty_area && !context.crossed) { return std::nullopt; }
    if (penalty_area_at(area, drop)) { return std::nullopt; }
    const bool bunker = bunker_at(area, ball);
    const bool outside = choice == relief_kind::bunker_outside;
    if (outside && (!bunker || penalty_area || bunker_at(area, drop))) { return std::nullopt; }
    if (bunker && !outside) {
        const bool same = std::any_of(area.zones.begin(), area.zones.end(), [&](const material_zone& zone) {
            return zone.type == material_zone_type::bunker && zone_contains(zone, ball) && zone_contains(zone, drop);
        });
        if (!same) { return std::nullopt; }
    }
    // A lateral drop cannot be nearer the hole. For back-on-line, the
    // selected point is the first ground contact on the line (Rule 14.3).
    constexpr float epsilon = 0.0001f;
    if (horizontal_distance(drop, pin) + epsilon < horizontal_distance(reference, pin)) { return std::nullopt; }
    if (choice == relief_kind::lateral) {
        if (penalty_area && water->yellow_penalty_area) { return std::nullopt; }
        if (horizontal_distance(drop, reference) > 2.0f * club_length + epsilon) { return std::nullopt; }
    } else if (choice == relief_kind::back_on_line || outside) {
        const glm::vec3 away = safe_normalize(horizontal(reference - pin), glm::vec3(0, 0, 1));
        const glm::vec3 offset = horizontal(drop - reference);
        if (glm::dot(offset, away) < 0 || glm::length(offset - away * glm::dot(offset, away)) > epsilon) { return std::nullopt; }
    } else { return std::nullopt; }
    return relief_result{resting_ball_position(area, drop, radius), practice ? 0 : (outside ? 2 : 1), false};
}

std::array<float, 10> relief_values(const relief_context& c) {
    return {c.available ? 1.0f : 0.0f, c.previous.x, c.previous.y, c.previous.z,
        c.previous_teed ? 1.0f : 0.0f, c.required ? 1.0f : 0.0f, c.crossed ? 1.0f : 0.0f,
        c.crossing.x, c.crossing.y, c.crossing.z};
}
relief_context relief_from_values(const float* v, const std::size_t count) {
    if (count != 10) { return {}; }
    return {v[0] != 0, {v[1], v[2], v[3]}, v[4] != 0, v[5] != 0, v[6] != 0, {v[7], v[8], v[9]}};
}

std::vector<relief_kind> relief_options(const play_area& area, const relief_context& context, const glm::vec3& ball) {
    if (!context.available) { return {}; }
    std::vector<relief_kind> choices{relief_kind::replay};
    const auto water = penalty_area_at(area, ball);
    if (context.required && (!water || !context.crossed)) { return choices; }
    if (!water || !water->yellow_penalty_area) { choices.push_back(relief_kind::lateral); }
    choices.push_back(relief_kind::back_on_line);
    if (bunker_at(area, ball)) { choices.push_back(relief_kind::bunker_outside); }
    return choices;
}
