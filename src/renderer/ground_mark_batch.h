#pragma once

// What play left on the ground drawn into the marker batch: the draped marks
// by paint a layer above the ground, and the divots' turf as flat boxes,
// grass up. GL-free.

#include "game/lighting_loader.h"
#include "renderer/world_marker_batch.h"

void append_ground_marks(world_marker_batch& batch, const world_marker_scene& scene, const marker_colors& colors);
