#pragma once

// Authored surface zones (green, bunker, water, fairway) that shape and
// colour the terrain, each its mapped outline, and the one test of where a
// point sits in one: everything that asks whether a point is in a zone, or
// how far in, goes through here. Edge blends (a bunker's lip, a pond's bank)
// fall off with distance from the edge in metres. Pure.

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

enum class material_zone_type {
    green,
    bunker,
    water,
    fairway,
    heavy_rough,
    unknown  // unrecognised type in the data; ignored by terrain building
};

// A zone is its outline on the ground: points (x, z) round its edge, either
// way round, the last joined back to the first, the edge never crossing
// itself. `islands` are the outlines of ground inside it that is not the
// zone's (an island green in a lake): inside the outline, clear of it and of
// each other. `center` and `half_size` are its box's (y 0), kept with it.
struct material_zone {
    material_zone_type type = material_zone_type::unknown;
    std::vector<glm::vec2> outline;
    std::vector<std::vector<glm::vec2>> islands;
    glm::vec3 center{0.0f};
    glm::vec2 half_size{0.0f};
    bool yellow_penalty_area = false;  // unmarked penalty areas are red (Rule 17.1d)
    float green_stimp_feet = 0.0f;  // zero inherits the place's green speed
};

// The zone of `type` round `outline` but for its `islands`, its box worked out.
material_zone make_material_zone(material_zone_type type, std::vector<glm::vec2> outline,
                                 std::vector<std::vector<glm::vec2>> islands = {});

// Calls `visit(a, b)` with the ends of every piece of the zone's edge: round
// its outline, then round each island.
template <typename visitor>
void each_zone_edge(const material_zone& zone, const visitor& visit) {
    const auto round = [&visit](const std::vector<glm::vec2>& ring) {
        for (std::size_t i = 0; i < ring.size(); ++i) {
            visit(ring[i], ring[(i + 1U) % ring.size()]);
        }
    };
    round(zone.outline);
    for (const std::vector<glm::vec2>& island : zone.islands) {
        round(island);
    }
}

// The edge a real course has through mapped `points` (round a zone, either
// way): a smooth closed curve through every one of them (centripetal
// Catmull–Rom, so no loops or cusps), as straight pieces none of which
// strays more than about `tolerance` metres from it. A span whose curve
// would make the edge cross itself (a neck narrower than its bulge) stays
// straight.
std::vector<glm::vec2> rounded_outline(const std::vector<glm::vec2>& points, float tolerance);

// Whether `position` (ignoring height) is inside the outline and on no island.
bool zone_contains(const material_zone& zone, const glm::vec3& position);

// How far (metres, ignoring height) `position` is from the zone's edge
// (its outline's or an island's), inside or out.
float zone_edge_distance(const material_zone& zone, const glm::vec3& position);

// How far inside the zone `position` is: its distance from the edge; nullopt
// outside.
std::optional<float> zone_depth_inside(const material_zone& zone, const glm::vec3& position);

// How far beyond the zone's edge `position` is: 0 inside.
float zone_distance_outside(const material_zone& zone, const glm::vec3& position);

// Half the size of the zone along world x and z: the box around it (about `center`).
inline glm::vec2 zone_half_extent(const material_zone& zone) {
    return zone.half_size;
}

// A piece of an edge: its two ends.
using zone_edge = std::array<glm::vec2, 2>;

// The pieces of `zone`'s edge outside all of `others`: where it is the edge
// of the ground they cover together.
std::vector<zone_edge> edge_outside(const material_zone& zone, const std::vector<const material_zone*>& others);

// How far (metres, ignoring height) `position` is from the nearest of `edges`.
float edges_distance(const std::vector<zone_edge>& edges, const glm::vec3& position);

// The zone's area in square metres, its islands left out.
float zone_area(const material_zone& zone);

// The zone cut into triangles that cover it exactly, its islands left out (ear
// clipping), each its three corners.
std::vector<std::array<glm::vec2, 3>> zone_triangles(const material_zone& zone);
