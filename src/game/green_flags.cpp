#include "game/green_flags.h"

#include "game/play_area.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <limits>

#include <glm/geometric.hpp>

namespace {
bool on_green(const play_area& area, const glm::vec3& position) {
    return sample_area(area, position).material == terrain_material::green;
}

float distance_to_segment(const glm::vec3& point, const glm::vec3& a, const glm::vec3& b) {
    const glm::vec3 along = horizontal(b - a);
    const float length_squared = glm::dot(along, along);
    const float t = length_squared > 0.0f ? std::clamp(glm::dot(horizontal(point - a), along) / length_squared, 0.0f, 1.0f) : 0.0f;
    return horizontal_distance(point, a + along * t);
}

bool flag_out_of(const std::vector<flag_out>& flags, const std::size_t hole) {
    return std::any_of(flags.begin(), flags.end(), [hole](const flag_out& flag) { return flag.hole == hole; });
}
}

std::vector<bool> flags_in_of(const std::vector<flag_out>& flags, const std::size_t holes) {
    std::vector<bool> in(holes, true);
    for (const flag_out& flag : flags) {
        if (flag.hole < holes) { in[flag.hole] = false; }
    }
    return in;
}

std::vector<int> holes_out(const std::vector<flag_out>& flags) {
    std::vector<int> holes;
    for (const flag_out& flag : flags) { holes.push_back(static_cast<int>(flag.hole)); }
    return holes;
}

const flag_out* flag_in_hands(const std::vector<flag_out>& flags, const std::uint64_t account) {
    const auto found = std::find_if(flags.begin(), flags.end(), [account](const flag_out& flag) { return flag.carrier == account; });
    return found != flags.end() ? &*found : nullptr;
}

float flagstick_length(const std::vector<cup>& cups, const std::size_t hole, const game_tuning& tuning) {
    const float own = hole < cups.size() ? cups[hole].flag_height_meters : 0.0f;
    return (own > 0.0f ? own : tuning.scale.pin_visual_height_meters) / tuning.scale.meters_per_world_unit;
}

glm::vec3 lying_flag_tip(const flag_out& flag, const std::vector<cup>& cups, const game_tuning& tuning) {
    return flag.foot + yaw_direction(flag.yaw) * flagstick_length(cups, flag.hole, tuning);
}

std::vector<snapshot_entry> lying_flag_entries(const std::vector<flag_out>& flags, const std::vector<cup>& cups,
                                               const game_tuning& tuning) {
    std::vector<snapshot_entry> entries;
    for (const flag_out& flag : flags) {
        if (flag.carrier) { continue; }
        snapshot_entry entry{snapshot_kind::flag, flag.foot, flag.yaw, false};
        entry.length = flagstick_length(cups, flag.hole, tuning);
        entries.push_back(entry);
    }
    return entries;
}

solid lying_flag_solid(const glm::vec3& foot, const float yaw, const float length, const game_tuning& tuning) {
    const float thickness = tuning.cup.flagstick_radius_meters / tuning.scale.meters_per_world_unit;
    solid stick;
    stick.kind = solid_kind::flagstick;
    stick.shape = solid_shape::wall;
    stick.base = foot;
    stick.end = foot + yaw_direction(yaw) * length;
    stick.radius = thickness;
    stick.height = 2.0f * thickness;
    stick.stops_ball = true;
    stick.restitution = tuning.solids.flagstick.restitution;
    stick.friction = tuning.solids.flagstick.friction;
    return stick;
}

std::optional<flag_action> flag_action_at(const std::vector<flag_out>& flags, const play_area& area,
                                          const glm::vec3& position, const std::uint64_t account, const float reach,
                                          const game_tuning& tuning) {
    if (const flag_out* held = flag_in_hands(flags, account)) {
        const bool at_cup = held->hole < area.cups.size() && on_green(area, position) &&
            horizontal_distance(position, area.cups[held->hole].centre) <= reach;
        return flag_action{at_cup ? flag_action_kind::put_back : flag_action_kind::lay_down, held->hole};
    }
    std::optional<flag_action> nearest;
    float best = std::numeric_limits<float>::max();
    for (const flag_out& flag : flags) {
        if (flag.carrier) { continue; }
        const float distance = distance_to_segment(position, flag.foot, lying_flag_tip(flag, area.cups, tuning));
        if (distance <= reach && distance < best) {
            best = distance;
            nearest = flag_action{flag_action_kind::pick_up, flag.hole};
        }
    }
    if (nearest) { return nearest; }
    if (!on_green(area, position)) { return std::nullopt; }
    for (std::size_t i = 0; i < area.cups.size(); ++i) {
        if (!flag_out_of(flags, i) && horizontal_distance(position, area.cups[i].centre) <= reach) {
            return flag_action{flag_action_kind::take_out, i};
        }
    }
    return std::nullopt;
}

flag_change change_of(const flag_action& action, const std::uint64_t actor, const std::vector<flag_out>& flags,
                      const std::vector<flag_out>& after) {
    flag_change change;
    change.kind = action.kind;
    change.hole = action.hole;
    change.actor = actor;
    // The lying flag the change concerns: picked up, before; laid down, after.
    const std::vector<flag_out>& lying = action.kind == flag_action_kind::pick_up ? flags : after;
    for (const flag_out& flag : lying) {
        if (flag.hole == action.hole && !flag.carrier) {
            change.foot = flag.foot;
            change.yaw = flag.yaw;
        }
    }
    return change;
}

flag_out laid_flag(const std::size_t hole, const play_area& area, const glm::vec3& position, const float yaw,
                   const game_tuning& tuning) {
    const glm::vec3 ahead = position + yaw_direction(yaw) * tuning.player.body_radius;
    return flag_out{hole, std::nullopt, sample_area(area, ahead).point, yaw};
}

std::optional<std::vector<flag_out>> apply_flag_action(const std::vector<flag_out>& flags, const play_area& area,
                                                       const flag_action& action, const std::uint64_t account,
                                                       const glm::vec3& position, const float yaw, const float reach,
                                                       const game_tuning& tuning) {
    const std::optional<flag_action> here = flag_action_at(flags, area, position, account, reach, tuning);
    if (!here || here->kind != action.kind || here->hole != action.hole) { return std::nullopt; }
    std::vector<flag_out> after = flags;
    const auto flag = std::find_if(after.begin(), after.end(), [&](const flag_out& out) { return out.hole == action.hole; });
    switch (action.kind) {
    case flag_action_kind::take_out:
        after.push_back(flag_out{action.hole, account, glm::vec3(0.0f), 0.0f});
        break;
    case flag_action_kind::pick_up:
        *flag = flag_out{action.hole, account, glm::vec3(0.0f), 0.0f};
        break;
    case flag_action_kind::lay_down:
        *flag = laid_flag(action.hole, area, position, yaw, tuning);
        break;
    case flag_action_kind::put_back:
        after.erase(flag);
        break;
    }
    return after;
}
