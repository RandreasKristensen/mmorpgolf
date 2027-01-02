#pragma once

// What play left on the ground drawn into the marker batch: the draped marks
// by paint a layer above the ground, and boxes: the divots' turf, grass up in
// its own grass's colour, rakes and sand bottles. GL-free.

#include "game/lighting_loader.h"
#include "renderer/world_marker_batch.h"

void append_ground_marks(world_marker_batch& batch, const world_marker_scene& scene, const scene_colors& colors);
