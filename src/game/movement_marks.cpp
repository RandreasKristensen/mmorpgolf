#include "game/movement_marks.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

namespace {
std::int64_t expiry(const mark_kind kind, const terrain_material ground, const std::int64_t now, const weather_state& weather,
                    const marks_tuning& tuning) {
    return now + static_cast<std::int64_t>(std::llround(static_cast<double>(mark_life_seconds(kind, ground, weather.rain, tuning)) * 1000.0));
}

float blend(const float dry, const float wet, const float wetness) {
    return dry + (wet - dry) * clamp01(wetness);
}

bool turf(const terrain_material material) {
    return material == terrain_material::fairway || material == terrain_material::rough || material == terrain_material::heavy_rough;
}

// How deep a tyre ruts `ground`, before sliding; 0 where it leaves nothing.
float rut_depth(const terrain_material ground, const float wetness, const marks_tuning& tuning) {
    if (ground == terrain_material::green) {
        return blend(tuning.green_rut_depth_meters, tuning.green_rut_wet_depth_meters, wetness);
    }
    if (ground == terrain_material::bunker) {
        return tuning.sand_rut_depth_meters;
    }
    if (turf(ground) && wetness >= tuning.tracks_min_wetness) {
        return blend(tuning.green_rut_depth_meters, tuning.green_rut_wet_depth_meters, wetness);
    }
    return 0.0f;
}

ground_mark rut_between(const glm::vec3& start, const glm::vec3& end, const terrain_material ground, const float depth,
                        const bool torn, const std::int64_t now, const weather_state& weather, const game_tuning& tuning) {
    const float unit = tuning.scale.meters_per_world_unit;
    ground_mark mark;
    mark.kind = mark_kind::tyre_rut;
    mark.ground = ground;
    mark.centre = 0.5f * (start + end);
    mark.yaw = yaw_towards(start, end);
    mark.length = horizontal_distance(start, end);
    mark.width = tuning.marks.tyre_width_meters / unit;
    mark.depth = depth / unit;
    mark.made_at_ms = now;
    mark.expires_at_ms = expiry(mark_kind::tyre_rut, ground, now, weather, tuning.marks);
    mark.torn = torn;
    return mark;
}
}

trail_step footprints_step(const mark_trail& trail, const play_area& area, const glm::vec3& feet, const float yaw,
                           const std::int64_t now_ms, const weather_state& weather, const game_tuning& tuning) {
    trail_step out{trail, {}};
    const terrain_sample ground = sample_area(area, feet);
    if (ground.top_solid >= 0 || ground.material != terrain_material::bunker) {
        out.trail.last_print.reset();
        return out;
    }
    const float unit = tuning.scale.meters_per_world_unit;
    const marks_tuning& marks = tuning.marks;
    if (trail.last_print && horizontal_distance(*trail.last_print, feet) < marks.footprint_stride_meters / unit) {
        return out;
    }
    const glm::vec3 left = yaw_left(yaw_direction(yaw));
    const float side = (trail.right_foot ? -1.0f : 1.0f) * 0.1f / unit;
    ground_mark print;
    print.kind = mark_kind::footprint;
    print.ground = terrain_material::bunker;
    print.centre = sample_area(area, feet + left * side).point;
    print.yaw = yaw;
    print.length = marks.footprint_length_meters / unit;
    print.width = marks.footprint_width_meters / unit;
    print.depth = blend(marks.footprint_depth_meters, marks.footprint_wet_depth_meters, weather.wetness) / unit;
    print.made_at_ms = now_ms;
    print.expires_at_ms = expiry(mark_kind::footprint, terrain_material::bunker, now_ms, weather, marks);
    out.marks.push_back(print);
    out.trail.last_print = feet;
    out.trail.right_foot = !trail.right_foot;
    return out;
}

trail_step tyres_step(const mark_trail& trail, const play_area& area, const glm::vec3& position, const float yaw,
                      const glm::vec2& velocity, const cart_spec& spec, const std::int64_t now_ms, const weather_state& weather,
                      const game_tuning& tuning) {
    trail_step out{trail, {}};
    const float unit = tuning.scale.meters_per_world_unit;
    const marks_tuning& marks = tuning.marks;
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 left = yaw_left(forward);
    // The rear axle, as cart_ground_under places the wheels about the body's middle.
    const glm::vec3 axle = position + forward * ((0.5f * (tuning.cart.body_front - tuning.cart.body_back) - 0.5f * spec.wheelbase_m) / unit);
    const float slide = std::abs(glm::dot(glm::vec3(velocity.x, 0.0f, velocity.y), left));
    const bool moving = glm::length(velocity) > 0.05f;
    for (std::size_t side = 0; side < 2; ++side) {
        const glm::vec3 wheel = axle + left * ((side == 0 ? 0.5f : -0.5f) * spec.track_m / unit);
        const terrain_sample ground = sample_area(area, wheel);
        const float depth = ground.top_solid >= 0 ? 0.0f : rut_depth(ground.material, weather.wetness, marks);
        std::optional<glm::vec3>& start = out.trail.rut_start[side];
        const bool same = start && out.trail.rut_ground[side] == ground.material && depth > 0.0f && moving;
        const float laid = start ? horizontal_distance(*start, wheel) : 0.0f;
        const bool turned = start && std::abs(wrap_angle(yaw - out.trail.rut_yaw[side])) > glm::radians(marks.rut_turn_degrees);
        // A rut under way ends where its ground changes, where it reaches a
        // segment's length or turns, or where the cart stops; the next one
        // starts where it ended, so a pass draws as one unbroken track.
        if (start && (!same || turned || laid >= marks.rut_segment_meters / unit)) {
            if (laid > 0.5f * marks.tyre_width_meters / unit) {
                out.marks.push_back(rut_between(*start, wheel, out.trail.rut_ground[side], out.trail.rut_depth[side],
                                                out.trail.rut_torn[side], now_ms, weather, tuning));
            }
            start.reset();
        }
        if (!start && depth > 0.0f && moving) {
            start = ground.point;
            out.trail.rut_ground[side] = ground.material;
            out.trail.rut_depth[side] = 0.0f;
            out.trail.rut_yaw[side] = yaw;
            out.trail.rut_torn[side] = false;
        }
        if (start) {
            out.trail.rut_depth[side] = std::max(out.trail.rut_depth[side], depth * (1.0f + marks.rut_slide_depth_scale * slide));
            out.trail.rut_torn[side] = out.trail.rut_torn[side] || (ground.material != terrain_material::bunker && slide > marks.rut_tear_slide_mps);
        }
    }
    return out;
}
