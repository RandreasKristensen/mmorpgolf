#include "core/render_turf.h"

#include "game/course_care.h"
#include "game/play_area.h"
#include "physics/vector_math.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

namespace {
constexpr float gravity = 9.81f;
constexpr float launch_radians = 0.87f;  // about 50 degrees, as a lofted club throws it
// The first flight covers this share of the way, the bounce the rest, lower.
constexpr float first_flight_share = 0.85f;
constexpr float bounce_launch_radians = 0.6f;
constexpr float flight_turns = 2.0f;
constexpr float thickness_share = 0.4f;
constexpr int clods = 4;
constexpr int crumbs = 6;

glm::vec3 on_ground(const play_area& area, const glm::vec3& point) {
    return glm::vec3(point.x, sample_area(area, point).point.y, point.z);
}

// How long a hop of `meters` launched so takes, on the level.
float hop_seconds(const float meters, const float launch) {
    return std::sqrt(2.0f * std::max(0.0f, meters) * std::tan(launch) / gravity);
}
}

glm::quat tilt_from_up(const glm::vec3& up) {
    const glm::vec3 to = safe_normalize(up, world_up);
    const glm::vec3 axis = glm::cross(world_up, to);
    const float turn = std::atan2(glm::length(axis), to.y);
    return glm::angleAxis(turn, safe_normalize(axis, glm::vec3(1.0f, 0.0f, 0.0f)));
}

render_turf_piece turf_box(const game_state& game, const turf_piece& piece, const glm::vec3& at, const float yaw) {
    const float scale = club_head_scale(game.tuning.scale);
    render_turf_piece box;
    box.position = at;
    box.yaw = yaw;
    box.length = scale * piece.length;
    box.width = scale * piece.width;
    box.thickness = thickness_share * box.width;
    box.grass = sample_area(game.area, piece.from).material;
    return box;
}

thrown_turf thrown_turf_at(const glm::vec3& from, const glm::vec3& to, const float ground, const float launch, const float seconds,
                           const float meters_per_world_unit) {
    const glm::vec3 across = horizontal(to - from);
    const float meters = glm::length(across) * meters_per_world_unit;
    const float first = hop_seconds(meters * first_flight_share, launch);
    const float second = hop_seconds(meters * (1.0f - first_flight_share), bounce_launch_radians);
    thrown_turf out;
    if (seconds >= first + second || first <= 0.0f) {
        out.at = to;
        out.landed = true;
        return out;
    }
    const bool bouncing = seconds >= first;
    const glm::vec3 bounce = glm::vec3(from.x, ground, from.z) + across * first_flight_share;
    const float whole = bouncing ? second : first;
    const float t = (bouncing ? seconds - first : seconds) / whole;
    out.at = bouncing ? glm::mix(bounce, to, t) : glm::mix(from, bounce, t);
    // A free fall's arc over the straight way between the ends.
    out.at.y += 0.5f * gravity * whole * whole * t * (1.0f - t) / meters_per_world_unit;
    const glm::vec3 axis = safe_normalize(glm::cross(world_up, across), glm::vec3(1.0f, 0.0f, 0.0f));
    out.tumble = glm::angleAxis(glm::two_pi<float>() * (bouncing ? t : flight_turns * t), axis);
    return out;
}

void add_turf_pieces(render_data& data, const game_state& game, const std::int64_t now, const float within) {
    const float unit = game.tuning.scale.meters_per_world_unit;
    for (const turf_piece& piece : game.marks.pieces) {
        if (piece.made_at_ms > now || turf_piece_held(game, piece.id) ||
            horizontal_distance(piece.position, game.player.position) > within) {
            continue;
        }
        const float seconds = static_cast<float>(now - piece.made_at_ms) / 1000.0f;
        const auto throw_to = [&](const glm::vec3& to, const float launch) {
            const glm::vec3 bounce = piece.from + horizontal(to - piece.from) * first_flight_share;
            return thrown_turf_at(piece.from, to, on_ground(game.area, bounce).y, launch, seconds, unit);
        };
        const render_turf_piece whole = turf_box(game, piece, piece.position, piece.yaw);
        const thrown_turf main = throw_to(piece.position, launch_radians);
        if (piece.whole) {
            render_turf_piece flying = whole;
            flying.position = main.at;
            flying.tilt = main.tumble;
            data.turf_pieces.push_back(flying);
        } else {
            // Broken: clods scattered round where it fell, the same each frame.
            for (int i = 0; i < clods; ++i) {
                const float angle = piece.yaw + glm::half_pi<float>() * static_cast<float>(i);
                const glm::vec3 spot = on_ground(game.area, piece.position + yaw_direction(angle) * ((0.4f + 0.3f * static_cast<float>(i)) * whole.length));
                const thrown_turf thrown = throw_to(spot, launch_radians + 0.08f * static_cast<float>(i - 1));
                render_turf_piece clod = whole;
                clod.position = thrown.at;
                clod.tilt = thrown.tumble;
                clod.yaw = angle;
                clod.length *= 0.35f;
                clod.width *= 0.5f;
                clod.thickness *= 0.6f;
                data.turf_pieces.push_back(clod);
            }
        }
        if (main.landed) {
            continue;
        }
        // Soil knocked loose, gone where it falls.
        for (int i = 0; i < crumbs; ++i) {
            const float share = static_cast<float>(i + 1) / static_cast<float>(crumbs);
            const float turn = piece.yaw + 2.4f * static_cast<float>(i);
            const glm::vec3 to = on_ground(game.area, glm::mix(piece.from, piece.position, 0.3f + 0.6f * share) +
                                                          yaw_direction(turn) * (1.5f * whole.length * share));
            const thrown_turf thrown = throw_to(to, launch_radians + 0.25f * (share - 0.5f));
            if (thrown.landed) {
                continue;
            }
            render_turf_piece crumb = whole;
            crumb.position = thrown.at;
            crumb.tilt = thrown.tumble;
            crumb.length = crumb.width = crumb.thickness = (0.1f + 0.08f * share) * whole.width;
            crumb.paint = ground_box_paint::soil;
            data.turf_pieces.push_back(crumb);
        }
    }
}
