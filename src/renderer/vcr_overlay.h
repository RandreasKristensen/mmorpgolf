#pragma once

// The visual tour's title (in the middle, as a camcorder superimposes one),
// the VCR's PLAY / PAUSE tag (top right, above the HUD and the menus' title),
// and the prompt lines along the bottom (looking into my bag, the highlighted
// club's name), drawn into the overlay batch like burn-in: blocky, with a dark edge.
// GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"
#include "renderer/ui_rect.h"

#include <string>
#include <vector>

// Where they are drawn, for the HUD to stay clear of.
ui_rect vcr_tag_box();
ui_rect prompt_box();

void draw_vcr_tag(overlay_batch& batch, const text_assets& text, const render_vcr& vcr);
// The visual tour's title in the middle and its keys along the bottom;
// nothing where they are empty.
void draw_vcr_title(overlay_batch& batch, const text_assets& text, const render_vcr& vcr);
// The prompt lines stacked in one box, bottom centre; nothing for none.
void draw_prompts(overlay_batch& batch, const text_assets& text, const std::vector<std::string>& lines);
