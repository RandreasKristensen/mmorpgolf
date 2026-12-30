#pragma once

// The marks moving leaves: a footprint each stride in sand, deeper in dry
// sand than in wet; a cart's tyres rutting greens and sand, and on wet turf
// leaving tracks that are only drawn. A rut is laid as segments up to
// rut_segment_meters, shorter through a turn, each starting where the last
// ended, so one pass is a few marks; it deepens with wetness and with how
// fast the cart slides sideways, and a slide tears turf. Pure, shared with the server,
// which lays them from the steps it accepts.

#include "game/game_tuning.h"
#include "game/ground_marks.h"
#include "game/play_area.h"
#include "game/weather.h"
#include "physics/cart_dynamics.h"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// What one walker or cart has under way: the last footprint, and each rear
// wheel's rut since its start (left, right) and the cart's heading there.
struct mark_trail {
    std::optional<glm::vec3> last_print;
    bool right_foot = false;
    std::array<std::optional<glm::vec3>, 2> rut_start{};
    std::array<terrain_material, 2> rut_ground{};
    std::array<float, 2> rut_depth{};
    std::array<float, 2> rut_yaw{};
    std::array<bool, 2> rut_torn{};
};

struct trail_step {
    mark_trail trail;
    std::vector<ground_mark> marks;
};

// A golfer's feet at `feet` facing `yaw`.
trail_step footprints_step(const mark_trail& trail, const play_area& area, const glm::vec3& feet, float yaw, std::int64_t now_ms,
                           const weather_state& weather, const game_tuning& tuning);

// A cart of `spec` standing at `position` (its pose) facing `yaw`, moving at
// `velocity` (m/s, world XZ); its rear wheels make the ruts.
trail_step tyres_step(const mark_trail& trail, const play_area& area, const glm::vec3& position, float yaw, const glm::vec2& velocity,
                      const cart_spec& spec, std::int64_t now_ms, const weather_state& weather, const game_tuning& tuning);
