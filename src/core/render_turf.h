#pragma once

// The turf divots left (game/ground_marks.h turf_piece), for the marker pass:
// each in the colour of the grass it was cut from, thrown up from its hole,
// tumbling and bouncing once to where it lies; a broken one as clods, each on
// its own way, with crumbs of soil in the air. Drawn only: where a piece lies
// was settled by its shot. GL-free.

#include "game/game_state.h"
#include "renderer/render_data.h"

#include <cstdint>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

// The turn that stands a box's up along `up`.
glm::quat tilt_from_up(const glm::vec3& up);
// `piece` whole at `at`, grass up.
render_turf_piece turf_box(const game_state& game, const turf_piece& piece, const glm::vec3& at, float yaw);

// Something thrown from `from` that comes to rest at `to`, `seconds` after.
struct thrown_turf {
    glm::vec3 at{0.0f};
    glm::quat tumble{1.0f, 0.0f, 0.0f, 0.0f};
    bool landed = false;
};
// `launch` radians up; `ground` the height where it bounces. World units, but for gravity's metres.
thrown_turf thrown_turf_at(const glm::vec3& from, const glm::vec3& to, float ground, float launch, float seconds,
                           float meters_per_world_unit);

void add_turf_pieces(render_data& data, const game_state& game, std::int64_t now, float within);
