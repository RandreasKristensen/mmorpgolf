#include "game/cart_bridge.h"

#include "game/play_area.h"
#include "physics/det_math.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <queue>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

namespace {
// Raised by less than this is on the ground.
constexpr float raised_tolerance = 0.001f;
// Kerb pieces are at most this long, so their level tops follow a deck's slope.
constexpr float kerb_piece_length = 0.5f;
// A kerb turns a bend's outside, or an end, in arcs of at most this (radians).
constexpr float kerb_arc = glm::pi<float>() / 8.0f;

struct surface_under {
    float height = 0.0f;  // the ground, or the pond's surface over its water
    bool water = false;
};

surface_under surface_under_at(const play_area& area, const glm::vec3& point) {
    const float ground = sample_terrain_mesh(area.ground, point, area.ground_y).point.y;
    const std::optional<float> level = water_level_at(area, point);
    return surface_under{level ? std::max(ground, *level) : ground, level.has_value()};
}

// Whether a pond, or the bank cut down to it, reaches within `reach` of `point`.
bool near_pond(const play_area& area, const glm::vec3& point, const float reach) {
    return std::any_of(area.zones.begin(), area.zones.end(), [&](const material_zone& zone) {
        return zone.type == material_zone_type::water &&
            std::abs(point.x - zone.center.x) <= zone.half_size.x + reach &&
            std::abs(point.z - zone.center.z) <= zone.half_size.y + reach &&
            (zone_contains(zone, point) || zone_edge_distance(zone, point) <= reach);
    });
}

glm::vec3 left_of(const glm::vec3& along) {
    return glm::vec3(along.z, 0.0f, -along.x);
}

// What the paths' graph (graph_of) knows of the ground at each node.
struct bridge_sites {
    std::vector<float> floor;    // the least height of a path's top there
    std::vector<bool> shore;     // a pond's bank reaches the path
    std::vector<bool> bridged;   // no path could follow the ground there
};

bridge_sites sites_of(const play_area& area, const std::vector<cart_path>& paths, const path_graph& graph,
                      const game_tuning& tuning) {
    bridge_sites sites{std::vector<float>(graph.nodes.size()), std::vector<bool>(graph.nodes.size(), false),
                       std::vector<bool>(graph.nodes.size(), false)};
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        sites.floor[i] = graph.nodes[i].y;
    }
    for (std::size_t p = 0; p < paths.size(); ++p) {
        const cart_path& path = paths[p];
        const float reach = path.half_width + tuning.terrain.zones.water_shore_meters;
        for (std::size_t i = 0; i < path.joints.size(); ++i) {
            const glm::vec3& joint = path.joints[i];
            if (!near_pond(area, joint, reach)) {
                continue;
            }
            const std::size_t node = graph.joint_nodes[p][i];
            sites.shore[node] = true;
            const glm::vec3 along = safe_normalize(
                horizontal(path.joints[std::min(i + 1, path.joints.size() - 1)] - path.joints[i > 0 ? i - 1 : 0]),
                glm::vec3(1.0f, 0.0f, 0.0f));
            const glm::vec3 side = left_of(along) * path.half_width;
            const std::array<surface_under, 3> across{surface_under_at(area, joint - side), surface_under_at(area, joint),
                                                      surface_under_at(area, joint + side)};
            const auto [low, high] = std::minmax_element(
                across.begin(), across.end(), [](const surface_under& a, const surface_under& b) { return a.height < b.height; });
            const bool wet = std::any_of(across.begin(), across.end(), [](const surface_under& at) { return at.water; });
            if (wet || high->height - low->height > tuning.cart_path.bridge_lean * 2.0f * path.half_width) {
                sites.bridged[node] = true;
                sites.floor[node] = std::max(sites.floor[node], high->height + tuning.cart_path.top_lift);
            }
        }
    }
    return sites;
}

// The nodes a bridge may come down from: its own, the shore round them and
// the first ones past it, on the bank as the land has it.
std::vector<bool> abutments(const path_graph& graph, const bridge_sites& sites) {
    std::vector<bool> in(graph.nodes.size(), false);
    std::vector<std::size_t> open;
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (sites.bridged[i]) {
            in[i] = true;
            open.push_back(i);
        }
    }
    while (!open.empty()) {
        const std::size_t node = open.back();
        open.pop_back();
        for (const std::size_t next : graph.links[node]) {
            if (in[next] || !sites.shore[node]) {
                continue;
            }
            in[next] = true;
            open.push_back(next);
        }
    }
    return in;
}

// Every node's height with the bridges coming down from their abutments no
// steeper than `grade`, highest first, for as long as that is over the ground.
// Past the shore, on land that falls as fast itself, they come down to it by
// half `grade` on top of its own fall, so they always meet it.
std::vector<float> graded(const path_graph& graph, const bridge_sites& sites, const float grade) {
    std::vector<float> height = sites.floor;
    const std::vector<bool> from = abutments(graph, sites);
    std::priority_queue<std::pair<float, std::size_t>> queue;
    for (std::size_t i = 0; i < from.size(); ++i) {
        if (from[i]) {
            queue.emplace(height[i], i);
        }
    }
    while (!queue.empty()) {
        const auto [top, node] = queue.top();
        queue.pop();
        if (top < height[node]) {
            continue;
        }
        for (const std::size_t next : graph.links[node]) {
            const float along = horizontal_distance(graph.nodes[node], graph.nodes[next]);
            const bool on_land = !sites.shore[node] && !sites.shore[next];
            const float drop = std::max(grade * along,
                                        on_land ? sites.floor[node] - sites.floor[next] + 0.5f * grade * along : 0.0f);
            const float reached = top - drop;
            if (reached > height[next] + raised_tolerance) {
                height[next] = reached;
                queue.emplace(reached, next);
            }
        }
    }
    return height;
}

// A stretch of a deck's edge, its ends at the deck's height.
struct deck_edge {
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
};

// The circle of `radius` round `centre` from the way `from` (a horizontal unit
// vector) on by `turn` radians, positive from x towards z.
void add_arc(std::vector<deck_edge>& edges, const glm::vec3& centre, const float radius, const glm::vec3& from,
             const float turn) {
    const int pieces = std::max(1, static_cast<int>(std::ceil(std::abs(turn) / kerb_arc)));
    const float start = det_atan2(from.z, from.x);
    const auto at = [&](const int k) {
        const float angle = start + turn * static_cast<float>(k) / static_cast<float>(pieces);
        return centre + glm::vec3(det_cos(angle), 0.0f, det_sin(angle)) * radius;
    };
    for (int k = 0; k < pieces; ++k) {
        edges.push_back(deck_edge{at(k), at(k + 1)});
    }
}

// Round the decks of `path`: both sides of each, the outside of its bends and
// its ends, `out` past its edge.
std::vector<deck_edge> deck_edges(const cart_path& path, const float out) {
    std::vector<deck_edge> edges;
    const float reach = path.half_width + out;
    std::optional<glm::vec3> before;
    for (std::size_t i = 0; i + 1 < path.joints.size(); ++i) {
        const glm::vec3& a = path.joints[i];
        const glm::vec3& b = path.joints[i + 1];
        const glm::vec3 along = safe_normalize(horizontal(b - a), glm::vec3(0.0f));
        if (along == glm::vec3(0.0f)) {
            continue;
        }
        if (is_deck(path, i)) {
            const glm::vec3 side = left_of(along) * reach;
            edges.push_back(deck_edge{a + side, b + side});
            edges.push_back(deck_edge{a - side, b - side});
        }
        if (path.bridged[i]) {
            if (!before) {
                add_arc(edges, a, reach, left_of(along), -glm::pi<float>());
            } else {
                const float turn = det_atan2(before->x * along.z - before->z * along.x, glm::dot(*before, along));
                if (std::abs(turn) > 0.02f) {
                    add_arc(edges, a, reach, turn > 0.0f ? left_of(*before) : -left_of(*before), turn);
                }
            }
        }
        before = along;
    }
    if (before && path.bridged.back()) {
        add_arc(edges, path.joints.back(), reach, left_of(*before), glm::pi<float>());
    }
    return edges;
}
}

std::vector<cart_path> raise_bridges(const play_area& area, std::vector<cart_path> paths, const game_tuning& tuning) {
    for (cart_path& path : paths) {
        path.bridged.assign(path.joints.size(), false);
    }
    const path_graph graph = graph_of(paths);
    const bridge_sites sites = sites_of(area, paths, graph, tuning);
    if (std::none_of(sites.bridged.begin(), sites.bridged.end(), [](const bool here) { return here; })) {
        return paths;
    }
    const std::vector<float> height = graded(graph, sites, tuning.cart_path.bridge_grade);
    for (std::size_t p = 0; p < paths.size(); ++p) {
        cart_path& path = paths[p];
        for (std::size_t i = 0; i < path.joints.size(); ++i) {
            const std::size_t node = graph.joint_nodes[p][i];
            path.bridged[i] = sites.bridged[node] || height[node] > sites.floor[node] + raised_tolerance;
            path.joints[i].y = height[node];
        }
    }
    return paths;
}

std::vector<solid> bridge_kerbs(const play_area& area, const game_tuning& tuning) {
    const cart_path_tuning& rules = tuning.cart_path;
    const float half_thickness = 0.5f * rules.kerb_width;
    std::vector<solid> kerbs;
    for (const cart_path& path : area.cart_paths) {
        for (const deck_edge& edge : deck_edges(path, half_thickness)) {
            const float length = horizontal_distance(edge.a, edge.b);
            const int pieces = std::max(1, static_cast<int>(std::ceil(length / kerb_piece_length)));
            const glm::vec3 along = safe_normalize(horizontal(edge.b - edge.a), glm::vec3(1.0f, 0.0f, 0.0f));
            for (int k = 0; k < pieces; ++k) {
                const glm::vec3 a = glm::mix(edge.a, edge.b, static_cast<float>(k) / static_cast<float>(pieces));
                const glm::vec3 b = glm::mix(edge.a, edge.b, static_cast<float>(k + 1) / static_cast<float>(pieces));
                const glm::vec3 middle = 0.5f * (a + b);
                // Within its own thickness of every path's edge is a joining path's mouth.
                const auto in_mouth = [&](const glm::vec3& at) {
                    return distance_past_cart_paths(area.cart_paths, at) < 0.5f * half_thickness;
                };
                if (in_mouth(middle) || in_mouth(a) || in_mouth(b)) {
                    continue;
                }
                const surface_under outside = surface_under_at(area, middle);
                if (!outside.water && middle.y - outside.height <= tuning.cart.step_up) {
                    continue;
                }
                const float foot = sample_terrain_mesh(area.ground, middle, area.ground_y).point.y;
                solid kerb;
                kerb.shape = solid_shape::box;
                kerb.kind = solid_kind::path;
                kerb.base = glm::vec3(middle.x, foot, middle.z);
                kerb.along = along;
                kerb.half_length = 0.5f * horizontal_distance(a, b);
                kerb.half_width = half_thickness;
                kerb.height = middle.y + rules.kerb_height - foot;
                kerb.stops_ball = true;
                kerb.stops_walker = true;
                kerb.stops_cart = true;
                kerb.walkable = true;
                kerb.restitution = tuning.solids.path.restitution;
                kerb.friction = tuning.solids.path.friction;
                kerbs.push_back(kerb);
            }
        }
    }
    return kerbs;
}

namespace {
// How far apart the surface is looked at on the way out from a cart: under a
// kerb's width, so none is stepped over.
constexpr float footing_step = 0.1f;

const solid* top_of(const play_area& area, const terrain_sample& sample) {
    return sample.top_solid >= 0 ? &area.solids[static_cast<std::size_t>(sample.top_solid)] : nullptr;
}

bool on_deck(const play_area& area, const terrain_sample& sample) {
    const solid* top = top_of(area, sample);
    return top != nullptr && top->deck;
}

bool on_kerb(const play_area& area, const terrain_sample& sample) {
    const solid* top = top_of(area, sample);
    return top != nullptr && is_bridge_kerb(*top);
}

// The height at `point` of the plane of the surface at `sample`.
float carried_on(const terrain_sample& sample, const glm::vec3& point) {
    const glm::vec3 normal = ground_normal(sample.normal);
    return sample.point.y -
        (normal.x * (point.x - sample.point.x) + normal.z * (point.z - sample.point.z)) / normal.y;
}
}

cart_footing cart_footing_at(const play_area& area, const glm::vec3& position, const float yaw, const cart_tuning& cart) {
    const glm::vec3 ahead = yaw_direction(yaw);
    cart_footing footing{sample_area(area, position), false};
    footing.on_bridge = on_deck(area, footing.under) ||
        on_deck(area, sample_area(area, position + ahead * cart.body_front)) ||
        on_deck(area, sample_area(area, position - ahead * cart.body_back));
    return footing;
}

float footing_height(const play_area& area, const cart_footing& footing, const glm::vec3& point, const cart_tuning& cart) {
    const terrain_sample there = sample_area(area, point);
    const bool deck = on_deck(area, there);
    if (!on_kerb(area, there) &&
        (deck ? std::abs(there.point.y - carried_on(footing.under, point)) <= cart.step_up : !footing.on_bridge)) {
        return there.point.y;
    }
    // Out from under the cart to the last of the surface it is on.
    const glm::vec3 way = horizontal(point - footing.under.point);
    const int steps = std::max(1, static_cast<int>(std::ceil(glm::length(way) / footing_step)));
    terrain_sample last = footing.under;
    for (int i = 1; i <= steps; ++i) {
        const glm::vec3 at = footing.under.point + way * (static_cast<float>(i) / static_cast<float>(steps));
        const terrain_sample next = sample_area(area, at);
        if (on_kerb(area, next) || std::abs(next.point.y - carried_on(last, at)) > cart.step_up) {
            return carried_on(last, point);
        }
        last = next;
    }
    return there.point.y;
}
