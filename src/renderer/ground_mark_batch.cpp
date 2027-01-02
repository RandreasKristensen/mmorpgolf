#include "renderer/ground_mark_batch.h"

#include "physics/vector_math.h"
#include "renderer/depth_layers.h"
#include "renderer/terrain_palette.h"

#include <array>
#include <cmath>
#include <cstddef>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

namespace {
glm::vec3 paint_color(const ground_paint paint, const marker_colors& colors) {
    switch (paint) {
    case ground_paint::soil: return colors.divot_soil;
    case ground_paint::sand_fill: return colors.divot_sand;
    case ground_paint::green_dent: return colors.green_dent;
    case ground_paint::turf_track: return colors.turf_track;
    case ground_paint::sand_shadow: return colors.sand_shadow;
    case ground_paint::green_track: return colors.green_track;
    case ground_paint::green_track_wet: return colors.green_track_wet;
    case ground_paint::green_track_edge: return colors.green_track_edge;
    case ground_paint::torn_turf: return colors.torn_turf;
    }
    return colors.divot_soil;
}

// What a paint fades towards: a track on a green towards its pressed
// shoulders, which are near the green's own colour; the rest keep theirs.
glm::vec3 faded_color(const ground_paint paint, const marker_colors& colors) {
    switch (paint) {
    case ground_paint::green_track:
    case ground_paint::green_track_wet:
    case ground_paint::torn_turf: return colors.green_track_edge;
    default: return paint_color(paint, colors);
    }
}

// Turf cut out in its hole's shape, round `base`, the middle of its underside:
// grass on top, soil round its edge and under it.
void append_turf_oval(world_marker_batch& batch, const glm::vec3& base, const glm::vec3& half_length, const glm::vec3& half_width,
                      const glm::vec3& up, const glm::vec3& grass, const glm::vec3& soil) {
    std::array<glm::vec3, divot_outline_points> rim;
    for (int i = 0; i < divot_outline_points; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(divot_outline_points);
        rim[static_cast<std::size_t>(i)] = base + half_length * std::cos(angle) + half_width * std::sin(angle);
    }
    const auto at = [&rim](const int i) { return rim[static_cast<std::size_t>((i + divot_outline_points) % divot_outline_points)]; };
    // Across it in strips between the points either side.
    for (int i = 1; 2 * i <= divot_outline_points; ++i) {
        batch.append_world_quad(at(1 - i) + up, at(i - 1) + up, at(i) + up, at(-i) + up, grass, 0.0f, true);
        batch.append_world_quad(at(-i), at(i), at(i - 1), at(1 - i), soil, 0.0f, true);
    }
    for (int i = 0; i < divot_outline_points; ++i) {
        batch.append_world_quad(at(i), at(i + 1), at(i + 1) + up, at(i) + up, soil, 0.0f, true);
    }
}

void append_turf(world_marker_batch& batch, const render_turf_piece& piece, const scene_colors& scene) {
    const marker_colors& colors = scene.markers;
    const glm::vec3 forward = piece.tilt * yaw_direction(piece.yaw) * (0.5f * piece.length);
    const glm::vec3 left = piece.tilt * yaw_left(yaw_direction(piece.yaw)) * (0.5f * piece.width);
    const glm::vec3 up = piece.tilt * glm::vec3(0.0f, piece.thickness, 0.0f);
    const glm::vec3 base = piece.position;
    if (piece.paint == ground_box_paint::turf) {
        append_turf_oval(batch, base, forward, left, up, terrain_material_color(scene.ground, piece.grass), colors.divot_soil);
        return;
    }
    // Underside corners round it, counter-clockwise seen from above.
    const glm::vec3 a = base - forward - left;
    const glm::vec3 b = base + forward - left;
    const glm::vec3 c = base + forward + left;
    const glm::vec3 d = base - forward + left;
    const glm::vec3 top = piece.paint == ground_box_paint::rake        ? colors.rake
                        : piece.paint == ground_box_paint::sand_bottle ? colors.sand_bottle
                        : piece.paint == ground_box_paint::sand        ? colors.divot_sand
                        : piece.paint == ground_box_paint::soil        ? colors.divot_soil
                                                                       : terrain_material_color(scene.ground, piece.grass);
    const glm::vec3 sides = top;
    batch.append_world_quad(a + up, b + up, c + up, d + up, top, 0.0f, true);
    batch.append_world_quad(d, c, b, a, sides, 0.0f, true);
    batch.append_world_quad(a, b, b + up, a + up, sides, 0.0f, true);
    batch.append_world_quad(b, c, c + up, b + up, sides, 0.0f, true);
    batch.append_world_quad(c, d, d + up, c + up, sides, 0.0f, true);
    batch.append_world_quad(d, a, a + up, d + up, sides, 0.0f, true);
}
}

void append_ground_marks(world_marker_batch& batch, const world_marker_scene& scene, const scene_colors& all) {
    const marker_colors& colors = all.markers;
    if (scene.ground_marks != nullptr) {
        batch.set_layer(ground_marks_layer);
        for (std::size_t fade = 0; fade < ground_fade_steps; ++fade) {
            const float share = static_cast<float>(fade) / static_cast<float>(ground_fade_steps);
            for (std::size_t i = 0; i < ground_paint_count; ++i) {
                const ground_paint paint = static_cast<ground_paint>(i);
                const glm::vec3 color = glm::mix(paint_color(paint, colors), faded_color(paint, colors), share);
                batch.append_world_triangles(scene.ground_marks->triangles[fade][i], color, 0.0f, marker_stencil::none);
            }
        }
        batch.set_layer(0);
    }
    if (scene.turf_pieces != nullptr) {
        for (const render_turf_piece& piece : *scene.turf_pieces) {
            append_turf(batch, piece, all);
        }
    }
}
