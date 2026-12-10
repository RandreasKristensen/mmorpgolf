#pragma once

// Raised artificial turf, built once with a course into the lit prop batch.
// The same tee_box dimensions define its walkable solid and its visible top.
#include "renderer/prop_batch.h"
#include "game/tee_box.h"
#include <vector>

void append_tee_mats(prop_batch& batch, const std::vector<tee_box>* tees, const marker_colors& colors);
