#include "renderer/ground_mark_batch.h"

#include "physics/vector_math.h"
#include "renderer/depth_layers.h"

namespace {
glm::vec3 paint_color(const ground_paint paint, const marker_colors& colors) {
    switch (paint) {
    case ground_paint::soil: return colors.divot_soil;
    case ground_paint::sand_fill: return colors.divot_sand;
    case ground_paint::green_dent: return colors.green_dent;
    case ground_paint::turf_track: return colors.turf_track;
    case ground_paint::sand_shadow: return colors.sand_shadow;
    }
    return colors.divot_soil;
}

void append_turf(world_marker_batch& batch, const render_turf_piece& piece, const marker_colors& colors) {
    const glm::vec3 forward = yaw_direction(piece.yaw) * (0.5f * piece.length);
    const glm::vec3 left = yaw_left(yaw_direction(piece.yaw)) * (0.5f * piece.width);
    const glm::vec3 up(0.0f, piece.thickness, 0.0f);
    const glm::vec3 base = piece.position;
    // Underside corners round it, counter-clockwise seen from above.
    const glm::vec3 a = base - forward - left;
    const glm::vec3 b = base + forward - left;
    const glm::vec3 c = base + forward + left;
    const glm::vec3 d = base - forward + left;
    const glm::vec3 top = piece.paint == ground_box_paint::rake        ? colors.rake
                        : piece.paint == ground_box_paint::sand_bottle ? colors.sand_bottle
                                                                       : colors.turf_grass;
    const glm::vec3 sides = piece.paint == ground_box_paint::turf ? colors.divot_soil : top;
    batch.append_world_quad(a + up, b + up, c + up, d + up, top, 0.0f, true);
    batch.append_world_quad(a, b, b + up, a + up, sides, 0.0f, true);
    batch.append_world_quad(b, c, c + up, b + up, sides, 0.0f, true);
    batch.append_world_quad(c, d, d + up, c + up, sides, 0.0f, true);
    batch.append_world_quad(d, a, a + up, d + up, sides, 0.0f, true);
}
}

void append_ground_marks(world_marker_batch& batch, const world_marker_scene& scene, const marker_colors& colors) {
    if (scene.ground_marks != nullptr) {
        batch.set_layer(ground_marks_layer);
        for (std::size_t i = 0; i < ground_paint_count; ++i) {
            batch.append_world_triangles(scene.ground_marks->triangles[i], paint_color(static_cast<ground_paint>(i), colors), 0.0f,
                                         marker_stencil::none);
        }
        batch.set_layer(0);
    }
    if (scene.turf_pieces != nullptr) {
        for (const render_turf_piece& piece : *scene.turf_pieces) {
            append_turf(batch, piece, colors);
        }
    }
}
