#include "game/care_rules.h"

#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
bool sand_mark(const ground_mark& mark) {
    return mark.ground == terrain_material::bunker &&
           (mark.kind == mark_kind::footprint || mark.kind == mark_kind::sand_crater || mark.kind == mark_kind::tyre_rut);
}

// Damage on a green repaired by hand (Rule 13.1c(2)): pitch marks and divot holes; tyre ruts only fade (owner).
bool repairable(const ground_mark& mark, const marks_tuning& tuning) {
    return mark.ground == terrain_material::green &&
           (mark.kind == mark_kind::pitch_mark || mark.kind == mark_kind::divot_hole ||
            (mark.kind == mark_kind::tyre_rut && tuning.tyre_repairable));
}

// How far `position` is from `mark`: from a rut's line, else its middle.
float distance_to(const ground_mark& mark, const glm::vec3& position) {
    if (mark.kind != mark_kind::tyre_rut) {
        return horizontal_distance(mark.centre, position);
    }
    const glm::vec3 forward = yaw_direction(mark.yaw);
    const float along = std::clamp(glm::dot(horizontal(position - mark.centre), forward), -0.5f * mark.length, 0.5f * mark.length);
    return horizontal_distance(mark.centre + forward * along, position);
}

template <class Wanted>
const ground_mark* nearest_mark(const place_marks& marks, const glm::vec3& position, const float reach, Wanted wanted) {
    const ground_mark* best = nullptr;
    float best_distance = reach;
    for (const ground_mark& mark : marks.marks) {
        const float distance = distance_to(mark, position);
        if (wanted(mark) && distance <= best_distance) {
            best = &mark;
            best_distance = distance;
        }
    }
    return best;
}

float reach_of(const game_tuning& tuning) {
    return tuning.marks.care_reach_meters / tuning.scale.meters_per_world_unit;
}

const ground_mark* divot_hole_near(const place_marks& marks, const glm::vec3& position, const game_tuning& tuning) {
    return nearest_mark(marks, position, reach_of(tuning), [](const ground_mark& mark) { return mark.kind == mark_kind::divot_hole; });
}

bool in_bunker(const play_area& area, const glm::vec3& position) {
    const terrain_sample ground = sample_area(area, position);
    return ground.top_solid < 0 && ground.material == terrain_material::bunker;
}

std::vector<const ground_mark*> raked_marks(const place_marks& marks, const glm::vec3& position, const game_tuning& tuning) {
    const float radius = tuning.marks.rake_radius_meters / tuning.scale.meters_per_world_unit;
    std::vector<const ground_mark*> out;
    for (const ground_mark& mark : marks.marks) {
        if (sand_mark(mark) && distance_to(mark, position) <= radius) {
            out.push_back(&mark);
        }
    }
    return out;
}

// Where something laid down by a golfer at `position` facing `yaw` lies: just past their feet.
glm::vec3 laid_at(const play_area& area, const glm::vec3& position, const float yaw, const game_tuning& tuning) {
    return sample_area(area, position + yaw_direction(yaw) * (0.5f * reach_of(tuning))).point;
}

std::vector<ground_mark> without(std::vector<ground_mark> marks, const std::uint64_t id) {
    marks.erase(std::remove_if(marks.begin(), marks.end(), [id](const ground_mark& mark) { return mark.id == id; }), marks.end());
    return marks;
}

ground_mark* mark_with(place_marks& marks, const std::uint64_t id) {
    const auto found = std::find_if(marks.marks.begin(), marks.marks.end(), [id](const ground_mark& mark) { return mark.id == id; });
    return found != marks.marks.end() ? &*found : nullptr;
}
}

glm::vec3 sand_bottle_spot(const glm::vec3& position, const float yaw, const cart_tuning& tuning) {
    const glm::vec3 forward = yaw_direction(yaw);
    const glm::vec3 at = tuning.sand_bottle_at;
    return position + yaw_left(forward) * at.x + world_up * at.y + forward * at.z;
}

std::vector<lying_rake> bunker_rakes(const play_area& area, const marks_tuning& tuning) {
    std::vector<lying_rake> rakes;
    for (const material_zone& zone : area.zones) {
        if (zone.type != material_zone_type::bunker || zone.outline.size() < 3) {
            continue;
        }
        const glm::vec2 middle(zone.center.x, zone.center.z);
        std::size_t nearest = 0;
        float nearest_distance = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < zone.outline.size(); ++i) {
            const float distance = glm::length(zone.outline[i] - middle);
            if (distance < nearest_distance) {
                nearest = i;
                nearest_distance = distance;
            }
        }
        const glm::vec2 edge = zone.outline[nearest];
        const glm::vec2 out = nearest_distance > 0.0f ? (edge - middle) / nearest_distance : glm::vec2(1.0f, 0.0f);
        const glm::vec2 along = zone.outline[(nearest + 1) % zone.outline.size()] - edge;
        const glm::vec2 spot = edge + out * tuning.rake_off_edge_meters;
        lying_rake rake;
        rake.id = static_cast<std::uint64_t>(rakes.size() + 1);
        rake.position = sample_area(area, glm::vec3(spot.x, 0.0f, spot.y)).point;
        rake.yaw = yaw_towards(glm::vec3(0.0f), glm::vec3(along.x, 0.0f, along.y));
        rakes.push_back(rake);
    }
    return rakes;
}

std::optional<care_action> care_action_at(const place_marks& marks, const play_area& area, const care_context& golfer,
                                          const game_tuning& tuning) {
    const glm::vec3& at = golfer.position;
    const float reach = reach_of(tuning);
    const auto holder_of = [&golfer, reach](const auto wanted) {
        const cart_holder* best = nullptr;
        for (const cart_holder& holder : golfer.holders) {
            if (holder.distance <= reach && wanted(holder) && (best == nullptr || holder.distance < best->distance)) {
                best = &holder;
            }
        }
        return best;
    };
    switch (golfer.hands.holding) {
    case care_hold::turf:
        if (const ground_mark* hole = divot_hole_near(marks, at, tuning)) {
            return care_action{care_action_kind::replace_divot, hole->id, distance_to(*hole, at)};
        }
        return care_action{care_action_kind::lay_turf, golfer.hands.item, 0.0f};
    case care_hold::sand_bottle:
        if (const ground_mark* hole = divot_hole_near(marks, at, tuning)) {
            return care_action{care_action_kind::fill_divot, hole->id, distance_to(*hole, at)};
        }
        if (const cart_holder* own = holder_of([&golfer](const cart_holder& h) { return h.owner == golfer.hands.item && !h.bottle_in; })) {
            return care_action{care_action_kind::return_bottle, own->owner, own->distance};
        }
        return std::nullopt;
    case care_hold::rake:
        if (!in_bunker(area, at)) {
            return care_action{care_action_kind::lay_rake, golfer.hands.item, 0.0f};
        }
        if (!raked_marks(marks, at, tuning).empty()) {
            return care_action{care_action_kind::rake_sand, 0, 0.0f};
        }
        return std::nullopt;
    case care_hold::none:
        break;
    }
    if (golfer.flag_in_hand) {
        return std::nullopt;
    }
    std::optional<care_action> best;
    const auto consider = [&best, reach](const care_action& action) {
        if (action.distance <= reach && (!best || action.distance < best->distance)) {
            best = action;
        }
    };
    for (const turf_piece& lying : marks.pieces) {
        if (lying.whole && !lying.carried) {
            consider(care_action{care_action_kind::pick_up_turf, lying.id, horizontal_distance(lying.position, at)});
        }
    }
    if (const ground_mark* mark = nearest_mark(marks, at, reach, [&tuning](const ground_mark& m) { return repairable(m, tuning.marks); })) {
        consider(care_action{care_action_kind::repair_mark, mark->id, distance_to(*mark, at)});
    }
    for (const lying_rake& rake : marks.rakes) {
        if (!rake.carried) {
            consider(care_action{care_action_kind::take_rake, rake.id, horizontal_distance(rake.position, at)});
        }
    }
    if (const cart_holder* full = holder_of([](const cart_holder& h) { return h.bottle_in; })) {
        consider(care_action{care_action_kind::take_bottle, full->owner, full->distance});
    }
    return best;
}

std::optional<care_result> apply_care_action(const place_marks& marks, const play_area& area, const care_context& golfer,
                                             const care_action& action, const std::int64_t now_ms, const float rain,
                                             const game_tuning& tuning) {
    const std::optional<care_action> wanted = care_action_at(marks, area, golfer, tuning);
    if (!wanted || wanted->kind != action.kind || wanted->target != action.target) {
        return std::nullopt;
    }
    care_result out{marks, golfer.hands, {}};
    const std::uint64_t piece_id = action.kind == care_action_kind::pick_up_turf ? action.target : golfer.hands.item;
    const std::uint64_t rake_id = action.kind == care_action_kind::take_rake ? action.target : golfer.hands.item;
    const auto piece = std::find_if(out.marks.pieces.begin(), out.marks.pieces.end(),
                                    [piece_id](const turf_piece& p) { return p.id == piece_id; });
    const auto rake = std::find_if(out.marks.rakes.begin(), out.marks.rakes.end(),
                                   [rake_id](const lying_rake& r) { return r.id == rake_id; });
    const bool turf_in_hand = action.kind == care_action_kind::replace_divot || action.kind == care_action_kind::lay_turf;
    if ((action.kind == care_action_kind::pick_up_turf || turf_in_hand) && piece == out.marks.pieces.end()) {
        return std::nullopt;
    }
    if ((action.kind == care_action_kind::take_rake || action.kind == care_action_kind::lay_rake) && rake == out.marks.rakes.end()) {
        return std::nullopt;
    }
    switch (action.kind) {
    case care_action_kind::pick_up_turf:
        piece->carried = true;
        piece->holder = golfer.account;
        out.hands = care_hands{care_hold::turf, piece->id};
        break;
    case care_action_kind::replace_divot:
        // The turf back, roots down: the hole is gone.
        out.fixed.push_back(*mark_with(out.marks, action.target));
        out.marks.marks = without(std::move(out.marks.marks), action.target);
        out.marks.pieces.erase(piece);
        out.hands = care_hands{};
        break;
    case care_action_kind::lay_turf:
        piece->carried = false;
        piece->holder = 0;
        piece->position = laid_at(area, golfer.position, golfer.yaw, tuning);
        out.hands = care_hands{};
        break;
    case care_action_kind::take_bottle:
        out.hands = care_hands{care_hold::sand_bottle, action.target};
        break;
    case care_action_kind::fill_divot: {
        ground_mark* hole = mark_with(out.marks, action.target);
        out.fixed.push_back(*hole);
        hole->kind = mark_kind::filled_divot;
        hole->made_at_ms = now_ms;
        hole->expires_at_ms = now_ms + static_cast<std::int64_t>(std::llround(
                                           static_cast<double>(mark_life_seconds(mark_kind::filled_divot, hole->ground, rain, tuning.marks)) * 1000.0));
        break;
    }
    case care_action_kind::return_bottle:
        out.hands = care_hands{};
        break;
    case care_action_kind::repair_mark:
        out.fixed.push_back(*mark_with(out.marks, action.target));
        out.marks.marks = without(std::move(out.marks.marks), action.target);
        break;
    case care_action_kind::take_rake:
        rake->carried = true;
        rake->holder = golfer.account;
        out.hands = care_hands{care_hold::rake, rake->id};
        break;
    case care_action_kind::rake_sand:
        for (const ground_mark* raked : raked_marks(marks, golfer.position, tuning)) {
            out.fixed.push_back(*raked);
            out.marks.marks = without(std::move(out.marks.marks), raked->id);
        }
        break;
    case care_action_kind::lay_rake:
        rake->carried = false;
        rake->holder = 0;
        rake->position = laid_at(area, golfer.position, golfer.yaw, tuning);
        rake->yaw = golfer.yaw + glm::half_pi<float>();
        out.hands = care_hands{};
        break;
    }
    return out;
}

bool improves_lie(const std::vector<ground_mark>& fixed, const glm::vec3& ball, const glm::vec3& target, const marks_tuning& tuning,
                  const float meters_per_world_unit) {
    const float stance = tuning.care_stance_meters / meters_per_world_unit;
    const float line = tuning.care_line_meters / meters_per_world_unit;
    const float half_width = tuning.care_line_half_width_meters / meters_per_world_unit;
    const glm::vec3 ahead = safe_normalize(horizontal(target - ball), glm::vec3(0.0f, 0.0f, 1.0f));
    for (const ground_mark& mark : fixed) {
        if (mark.ground == terrain_material::green) {
            continue;  // Rule 13.1c(2): damage on a putting green may be repaired
        }
        const glm::vec3 offset = horizontal(mark.centre - ball);
        const float along = glm::dot(offset, ahead);
        const float across = glm::length(offset - ahead * along);
        if (glm::length(offset) <= stance || (along >= 0.0f && along <= line && across <= half_width + 0.5f * mark.width)) {
            return true;
        }
    }
    return false;
}

bool care_pays(const ground_mark& mark, const std::uint64_t account, const std::int64_t last_stroke_ms) {
    return mark.account != account || mark.made_at_ms < last_stroke_ms;
}
