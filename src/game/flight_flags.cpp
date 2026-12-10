#include "game/flight_flags.h"

#include "game/area_solids.h"

#include <algorithm>

namespace {
bool adds(const flag_action_kind kind) {
    return kind == flag_action_kind::lay_down || kind == flag_action_kind::put_back;
}

bool in_cup(const flag_action_kind kind) {
    return kind == flag_action_kind::take_out || kind == flag_action_kind::put_back;
}

// Whether `added` put in the flag `removed` takes away.
bool same_flag(const flag_change& added, const flag_change& removed) {
    return added.hole == removed.hole && in_cup(added.kind) == in_cup(removed.kind) &&
        (in_cup(added.kind) || added.foot == removed.foot);
}

bool solid_of(const solid& thing, const flag_change& change, const std::vector<cup>& cups) {
    if (thing.kind != solid_kind::flagstick) {
        return false;
    }
    if (!in_cup(change.kind)) {
        return thing.shape == solid_shape::wall && thing.base == change.foot;
    }
    const glm::vec3& centre = cups[change.hole].centre;
    return thing.shape != solid_shape::wall && thing.base.x == centre.x && thing.base.z == centre.z;
}

std::vector<solid> flag_solids(const flag_change& change, const std::vector<cup>& cups, const game_tuning& tuning) {
    if (!in_cup(change.kind)) {
        return {lying_flag_solid(change.foot, change.yaw, flagstick_length(cups, change.hole, tuning), tuning)};
    }
    std::vector<bool> only(cups.size(), false);
    only[change.hole] = true;
    return standing_flagstick_solids(cups, only, tuning);
}
}

flagged_course course_after_flag_changes(const shot_course& flown, const std::vector<flag_change>& changes, const std::size_t count,
                                         const game_tuning& tuning) {
    flagged_course out{flown, flown.dynamic.size(), {}};
    const std::vector<cup>& cups = flown.area.cups;
    std::vector<std::size_t> present;  // the changes whose added flag is still there
    for (std::size_t i = 0; i < std::min(count, changes.size()); ++i) {
        const flag_change& change = changes[i];
        if (change.hole >= cups.size()) {
            continue;
        }
        if (adds(change.kind)) {
            present.push_back(i);
            continue;
        }
        const auto added = std::find_if(present.begin(), present.end(),
                                        [&](const std::size_t j) { return same_flag(changes[j], change); });
        if (added != present.end()) {
            present.erase(added);
            continue;
        }
        for (std::size_t s = 0; s < out.added_from; ++s) {
            if (solid_of(out.course.dynamic[s], change, cups)) {
                out.course.dynamic[s].stops_ball = false;
            }
        }
    }
    for (const std::size_t i : present) {
        for (const solid& thing : flag_solids(changes[i], cups, tuning)) {
            out.course.dynamic.push_back(thing);
            out.added_by.push_back(i);
        }
    }
    return out;
}

std::optional<std::size_t> adding_change(const flagged_course& course, const std::size_t index) {
    if (index < course.added_from || index - course.added_from >= course.added_by.size()) {
        return std::nullopt;
    }
    return course.added_by[index - course.added_from];
}
