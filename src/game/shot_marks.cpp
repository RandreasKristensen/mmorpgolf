#include "game/shot_marks.h"

#include "game/delivery.h"
#include "game/tee_box.h"
#include "physics/det_math.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

namespace {
// Turf a club cuts: fairway, rough and greens alike (a green's may be repaired, Rule 13.1c(2)).
bool turf_ground(const terrain_material material) {
    return material == terrain_material::fairway || material == terrain_material::rough ||
           material == terrain_material::heavy_rough || material == terrain_material::green;
}

// A raised practice mat: struck off, it takes no turf (a grass tee does).
bool on_mat(const play_area& area, const glm::vec3& position) {
    return std::any_of(area.tee_boxes.begin(), area.tee_boxes.end(),
                       [&position](const tee_box& box) { return !box.grass && on_tee_box(box, position); });
}

std::int64_t at_ms(const shot_record& record, const float seconds) {
    return record.setup.shot_at + static_cast<std::int64_t>(std::llround(static_cast<double>(seconds) * 1000.0));
}

ground_mark made(const mark_kind kind, const terrain_sample& ground, const float yaw, const float length, const float width,
                 const float depth, const std::int64_t when, const shot_course& course, const marks_tuning& tuning) {
    ground_mark mark;
    mark.kind = kind;
    mark.ground = ground.material;
    mark.centre = ground.point;
    mark.yaw = yaw;
    mark.length = length;
    mark.width = width;
    mark.depth = depth;
    mark.made_at_ms = when;
    const float life = mark_life_seconds(kind, ground.material, course.weather.rain, tuning);
    mark.expires_at_ms = when + static_cast<std::int64_t>(std::llround(static_cast<double>(life) * 1000.0));
    return mark;
}

// The divot a strike from `record` takes, and its turf.
void add_divot(shot_marks& out, const shot_record& record, const club_definition& club, const shot_course& course,
               const game_tuning& tuning) {
    const marks_tuning& marks = tuning.marks;
    const shot_setup& setup = record.setup;
    const float loft = club.spec.static_loft_degrees;
    if (club.club_class == "putter" || loft < marks.divot_min_loft_degrees || setup.backswing < marks.divot_min_backswing ||
        on_mat(course.area, setup.ball_start)) {
        return;
    }
    const terrain_sample under = sample_area(course.area, setup.ball_start);
    if (under.top_solid >= 0 || !turf_ground(under.material)) {
        return;
    }
    const float unit = tuning.scale.meters_per_world_unit;
    const float wet = clamp01(course.weather.wetness);
    const bool rough = under.material == terrain_material::rough || under.material == terrain_material::heavy_rough;
    // As deep as the strike digs: a full, on-time swing's depth, fat deeper and thin shallower.
    const float swing_share = std::min(1.0f, setup.backswing);
    const float timing = std::max(0.0f, 1.0f + marks.divot_timing_depth * setup.strike_timing);
    const float spread = 1.0f + marks.divot_size_spread * (2.0f * dice_uniform(record.seed, shot_marks_step, 4) - 1.0f);
    const float depth_m = marks.divot_depth_meters * swing_share * timing * spread * (rough ? marks.divot_rough_scale : 1.0f) *
                          (1.0f + (marks.divot_wet_scale - 1.0f) * wet);
    if (depth_m < marks.divot_min_depth_meters) {
        return;  // struck thin: it skims the grass
    }
    // As long as the head runs below the ground at its angle of attack; as wide as the head.
    const float attack = std::max(std::abs(club_delivery(club, setup, tuning.swing).attack), glm::radians(marks.divot_min_attack_degrees));
    const float length = depth_m * det_cos(attack) / det_sin(attack) * marks.divot_length_share / unit;
    const float width = club.spec.head_length_meters * marks.divot_width_share / unit;
    const float depth = depth_m / unit;
    const float yaw = setup.aim_angle;
    const glm::vec3 forward = yaw_direction(yaw);
    const terrain_sample hole = sample_area(course.area, setup.ball_start + forward * (0.5f * length));
    if (!turf_ground(hole.material)) {
        return;
    }
    const std::int64_t struck = at_ms(record, 0.0f);
    out.marks.push_back(made(mark_kind::divot_hole, hole, yaw, length, width, depth, struck, course, marks));

    const float whole_chance =
        (marks.divot_whole_dry + (marks.divot_whole_wet - marks.divot_whole_dry) * wet) * (rough ? marks.divot_whole_rough_scale : 1.0f);
    const float throw_share = dice_uniform(record.seed, shot_marks_step, 1);
    const float scatter = glm::radians(marks.turf_throw_scatter_degrees) * (2.0f * dice_uniform(record.seed, shot_marks_step, 2) - 1.0f);
    const float thrown = (marks.turf_throw_min_meters + (marks.turf_throw_max_meters - marks.turf_throw_min_meters) * throw_share) / unit;
    turf_piece piece;
    piece.from = hole.point;
    piece.position = sample_area(course.area, hole.point + yaw_direction(yaw + scatter) * thrown).point;
    piece.yaw = glm::two_pi<float>() * dice_uniform(record.seed, shot_marks_step, 3);
    piece.length = length;
    piece.width = width;
    piece.whole = dice_uniform(record.seed, shot_marks_step, 0) < whole_chance;
    piece.made_at_ms = struck;
    piece.expires_at_ms = struck + static_cast<std::int64_t>(std::llround(static_cast<double>(marks.turf_piece_seconds) * 1000.0));
    out.pieces.push_back(piece);
}
}

shot_marks marks_from_shot(const shot_record& record, const shot_result& result, const club_definition& club,
                           const shot_course& course, const game_tuning& tuning) {
    const marks_tuning& marks = tuning.marks;
    const float unit = tuning.scale.meters_per_world_unit;
    const float wet = clamp01(course.weather.wetness);
    shot_marks out;
    add_divot(out, record, club, course, tuning);

    const shot_setup& setup = record.setup;
    if (club.club_class != "putter" && lie_at(course.area, setup.ball_start) == ball_lie::bunker) {
        const glm::vec3 behind = setup.ball_start - yaw_direction(setup.aim_angle) * (0.25f * marks.explosion_length_meters / unit);
        out.marks.push_back(made(mark_kind::sand_crater, sample_area(course.area, behind), setup.aim_angle,
                                 marks.explosion_length_meters / unit, marks.explosion_width_meters / unit,
                                 marks.explosion_depth_meters / unit, at_ms(record, 0.0f), course, marks));
    }

    bool pitched = false;
    const float pitch_speed = marks.pitch_speed_mps * (1.0f + (marks.pitch_wet_speed_scale - 1.0f) * wet);
    for (const shot_event& event : result.events) {
        if (event.kind != shot_event_kind::land) {
            continue;
        }
        const terrain_sample ground = sample_area(course.area, shot_position_at(result, event.time));
        if (ground.top_solid >= 0) {
            continue;
        }
        if (event.material == terrain_material::green && !pitched && event.speed_mps > pitch_speed) {
            pitched = true;
            const float depth = std::min(marks.pitch_max_depth_meters, (event.speed_mps - pitch_speed) * marks.pitch_depth_per_mps);
            const float share = marks.pitch_max_depth_meters > 0.0f ? depth / marks.pitch_max_depth_meters : 1.0f;
            const float width =
                2.0f * (marks.pitch_min_radius_meters + (marks.pitch_radius_meters - marks.pitch_min_radius_meters) * share) / unit;
            // Longer the way it came down from.
            const glm::vec3 before = shot_position_at(result, std::max(0.0f, event.time - 0.05f));
            const float came = yaw_towards(before, ground.point);
            out.marks.push_back(made(mark_kind::pitch_mark, ground, came, width * (1.0f + marks.pitch_stretch * share), width,
                                     depth / unit, at_ms(record, event.time), course, marks));
        } else if (event.material == terrain_material::bunker) {
            const float size = 2.0f * marks.sand_landing_radius_meters / unit;
            out.marks.push_back(made(mark_kind::sand_crater, ground, 0.0f, size, size, marks.sand_landing_depth_meters / unit,
                                     at_ms(record, event.time), course, marks));
        }
    }
    return out;
}
