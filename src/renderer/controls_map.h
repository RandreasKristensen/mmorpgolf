#pragma once

// The controls map, drawn from the key and action text in en.json. GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"

void draw_controls_map(overlay_batch& batch, const text_assets& text);
