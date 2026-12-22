#include "game/ground_marks.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>

namespace {
bool in_sand(const ground_mark& mark) {
    return mark.ground == terrain_material::bunker;
}

// Where `position` lies in the mark's frame: along its length and to its left.
glm::vec2 local_of(const ground_mark& mark, const glm::vec3& position) {
    const glm::vec3 forward = yaw_direction(mark.yaw);
    const glm::vec3 left = yaw_left(forward);
    const glm::vec3 offset = horizontal(position - mark.centre);
    return glm::vec2(glm::dot(offset, forward), glm::dot(offset, left));
}

// A rut runs its length at one depth across; every other mark is a bowl.
bool is_rut(const ground_mark& mark) {
    return mark.kind == mark_kind::tyre_rut;
}

// The dent's height gradient at `position` (rise per run, world XZ), zero outside it.
glm::vec3 dent_gradient(const ground_mark& mark, const glm::vec3& position) {
    const float half_length = 0.5f * mark.length;
    const float half_width = 0.5f * mark.width;
    if (!(half_length > 0.0f) || !(half_width > 0.0f) || mark_depth_at(mark, position) <= 0.0f) {
        return glm::vec3(0.0f);
    }
    const glm::vec2 at = local_of(mark, position);
    // Height -depth (1 - q): its slope rises outwards from the middle.
    const float along = is_rut(mark) ? 0.0f : 2.0f * mark.depth * at.x / (half_length * half_length);
    const float across = 2.0f * mark.depth * at.y / (half_width * half_width);
    const glm::vec3 forward = yaw_direction(mark.yaw);
    return forward * along + yaw_left(forward) * across;
}
}

bool mark_in_play(const ground_mark& mark) {
    return !is_rut(mark) || mark.ground == terrain_material::green || in_sand(mark);
}

float mark_depth_at(const ground_mark& mark, const glm::vec3& position) {
    const float half_length = 0.5f * mark.length;
    const float half_width = 0.5f * mark.width;
    if (!(half_length > 0.0f) || !(half_width > 0.0f)) {
        return 0.0f;
    }
    const glm::vec2 at = local_of(mark, position);
    const float across = at.y / half_width;
    if (is_rut(mark)) {
        return std::abs(at.x) <= half_length && std::abs(across) < 1.0f ? mark.depth * (1.0f - across * across) : 0.0f;
    }
    const float along = at.x / half_length;
    const float q = along * along + across * across;
    return q < 1.0f ? mark.depth * (1.0f - q) : 0.0f;
}

const ground_mark* mark_at(const std::vector<ground_mark>& marks, const glm::vec3& position) {
    const ground_mark* deepest = nullptr;
    float deepest_depth = 0.0f;
    for (const ground_mark& mark : marks) {
        if (!mark_in_play(mark)) {
            continue;
        }
        const float depth = mark_depth_at(mark, position);
        if (depth > deepest_depth) {
            deepest = &mark;
            deepest_depth = depth;
        }
    }
    return deepest;
}

terrain_sample marked_ground(const terrain_sample& ground, const std::vector<ground_mark>& marks) {
    const ground_mark* mark = mark_at(marks, ground.point);
    if (mark == nullptr) {
        return ground;
    }
    terrain_sample out = ground;
    out.normal = safe_normalize(ground_normal(ground.normal) - dent_gradient(*mark, ground.point), ground.normal);
    return out;
}

turf marked_turf(const turf& surface, const ground_mark& mark, const marks_tuning& tuning) {
    turf out = surface;
    if (mark.ground == terrain_material::green) {
        out.stimp_feet *= tuning.green_mark_stimp_scale;
    }
    if (in_sand(mark)) {
        out.plug_speed *= tuning.sand_mark_plug_scale;
    }
    return out;
}

marked_strike strike_from_mark(const delivery& swing, const lie_contact& contact, const ground_mark& mark,
                               const game_tuning& tuning) {
    const marks_tuning& marks = tuning.marks;
    marked_strike out{swing, contact};
    switch (mark.kind) {
    case mark_kind::divot_hole:
        out.swing.club_speed *= 1.0f - marks.divot_speed_loss;
        out.swing.strike_high -= mark.depth * tuning.scale.meters_per_world_unit;
        break;
    case mark_kind::filled_divot:
        out.contact.grip_share = std::min(out.contact.grip_share, marks.filled_grip_share);
        break;
    case mark_kind::footprint:
    case mark_kind::sand_crater:
    case mark_kind::tyre_rut:
        if (in_sand(mark) && out.contact.sand) {
            out.contact.sand->speed_share *= marks.sand_mark_speed_scale;
            out.contact.sand->spin_share *= marks.sand_mark_spin_scale;
        }
        break;
    case mark_kind::pitch_mark:
        break;
    }
    return out;
}

float mark_life_seconds(const mark_kind kind, const terrain_material ground, const float rain, const marks_tuning& tuning) {
    const bool sand = ground == terrain_material::bunker;
    float seconds = 0.0f;
    switch (kind) {
    case mark_kind::divot_hole:
        seconds = tuning.divot_hole_seconds;
        break;
    case mark_kind::filled_divot:
        seconds = tuning.filled_divot_seconds;
        break;
    case mark_kind::pitch_mark:
        seconds = tuning.pitch_mark_seconds;
        break;
    case mark_kind::tyre_rut:
        seconds = ground == terrain_material::green ? tuning.green_tyre_seconds : sand ? tuning.footprint_seconds : tuning.tyre_seconds;
        break;
    case mark_kind::footprint:
        seconds = tuning.footprint_seconds;
        break;
    case mark_kind::sand_crater:
        seconds = tuning.sand_crater_seconds;
        break;
    }
    return sand ? seconds * (1.0f + (tuning.rain_sand_life_share - 1.0f) * clamp01(rain)) : seconds;
}

std::vector<ground_mark> marks_for_record(const std::vector<ground_mark>& marks, const glm::vec3& from, const std::int64_t at_ms,
                                          const game_tuning& tuning) {
    const float radius = tuning.marks.record_radius_meters / tuning.scale.meters_per_world_unit;
    std::vector<ground_mark> out;
    for (const ground_mark& mark : marks) {
        if (mark_in_play(mark) && mark.made_at_ms <= at_ms && mark.expires_at_ms > at_ms &&
            horizontal_distance(mark.centre, from) <= radius) {
            out.push_back(mark);
        }
    }
    std::sort(out.begin(), out.end(), [&from](const ground_mark& a, const ground_mark& b) {
        const float da = horizontal_distance(a.centre, from);
        const float db = horizontal_distance(b.centre, from);
        return da != db ? da < db : a.id < b.id;
    });
    if (out.size() > static_cast<std::size_t>(std::max(0, tuning.marks.record_max))) {
        out.resize(static_cast<std::size_t>(tuning.marks.record_max));
    }
    return out;
}

std::vector<ground_mark> unexpired_marks(std::vector<ground_mark> marks, const std::int64_t now_ms) {
    marks.erase(std::remove_if(marks.begin(), marks.end(), [now_ms](const ground_mark& mark) { return mark.expires_at_ms <= now_ms; }),
                marks.end());
    return marks;
}

std::vector<turf_piece> unexpired_pieces(std::vector<turf_piece> pieces, const std::int64_t now_ms) {
    pieces.erase(std::remove_if(pieces.begin(), pieces.end(), [now_ms](const turf_piece& piece) { return piece.expires_at_ms <= now_ms; }),
                 pieces.end());
    return pieces;
}

std::vector<ground_mark> with_marks(std::vector<ground_mark> marks, const std::vector<ground_mark>& added,
                                    const marks_tuning& tuning) {
    marks.insert(marks.end(), added.begin(), added.end());
    const std::size_t cap = static_cast<std::size_t>(std::max(0, tuning.place_max));
    if (marks.size() > cap) {
        std::stable_sort(marks.begin(), marks.end(),
                         [](const ground_mark& a, const ground_mark& b) { return a.made_at_ms < b.made_at_ms; });
        marks.erase(marks.begin(), marks.begin() + static_cast<std::ptrdiff_t>(marks.size() - cap));
    }
    return marks;
}
