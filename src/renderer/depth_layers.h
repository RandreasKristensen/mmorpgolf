#pragma once

// Depth offsets for what lies flat on the ground, in one place so they stay in
// order: the material overlay (greens, bunkers) pulled forward of the ground
// (terrain_renderer.cpp), and the marks play leaves (ground_mark_batch.h) a
// marker layer (world_marker_renderer: offset -layer, -layer) forward of that.

inline constexpr float material_overlay_offset_factor = -1.0f;
inline constexpr float material_overlay_offset_units = -2.0f;

inline constexpr int ground_marks_layer = 4;
static_assert(-static_cast<float>(ground_marks_layer) < material_overlay_offset_factor &&
                  -static_cast<float>(ground_marks_layer) < material_overlay_offset_units,
              "marks must lie forward of the material overlay");
