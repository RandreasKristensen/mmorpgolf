#pragma once

// A shot's flight line, mine or another player's, drawn alike for everyone:
// it follows the ball from the strike, so the whole flight shows when it
// lands, and fades over flight_path.fade_seconds once the ball rests. Past
// flight_path.max_points it is thinned evenly, keeping its shape.

#include "game/game_tuning.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

struct flight_line {
    std::vector<glm::vec3> points;
    float rested_seconds = 0.0f;  // since the ball came to rest
    int thinned = 0;  // times thinned: points are kept 2^thinned spacings apart
};

inline void extend_flight_line(flight_line& line, const glm::vec3& point, const flight_path_tuning& tuning) {
    std::vector<glm::vec3>& points = line.points;
    const float spacing = tuning.min_point_spacing * static_cast<float>(1 << std::min(line.thinned, 16));
    if (!points.empty() && glm::length(point - points.back()) < spacing) {
        return;
    }
    points.push_back(point);
    const std::size_t max_points = static_cast<std::size_t>(std::max(2, tuning.max_points));
    if (points.size() > max_points) {
        // Every other point goes, evenly along the line, and later points are
        // kept as far apart; the strike's and the ball's stay.
        std::vector<glm::vec3> thinned;
        thinned.reserve(points.size());
        for (std::size_t i = 0; i + 1 < points.size(); i += 2) { thinned.push_back(points[i]); }
        thinned.push_back(points.back());
        points = std::move(thinned);
        ++line.thinned;
    }
}

inline bool flight_line_faded(const flight_line& line, const flight_path_tuning& tuning) {
    return line.rested_seconds >= tuning.fade_seconds;
}

inline float flight_line_alpha(const flight_line& line, const flight_path_tuning& tuning) {
    if (line.rested_seconds <= 0.0f) {
        return tuning.alpha;
    }
    return tuning.fade_seconds > 0.0f ?tuning.alpha * std::max(0.0f, 1.0f - line.rested_seconds / tuning.fade_seconds) : 0.0f;
}
