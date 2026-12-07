#pragma once

// The club display, one row per carry slot: carried clubs (a skill icon and
// name, the one in hand bright), then mine laid down (dim, marked down),
// empty hands, and slots still locked (the level that opens each), so the
// rows teach how many clubs I may carry. The same bounds anchor the effect
// shelf and XP drops alongside the list.
#include "game/pixel_icon.h"
#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

#include <optional>
#include <string>
#include <vector>

struct render_carried_club {
    std::string name;
    std::optional<pixel_icon> icon;  // none for an empty or locked slot
    bool in_hand = false;
    bool marked = false;  // the one F swaps for, looking into my bag
};

ui_rect carried_clubs_box(const overlay_grid& grid, std::size_t count);
void draw_carried_clubs(overlay_batch& batch, const text_assets& text,
    const std::vector<render_carried_club>& clubs);
