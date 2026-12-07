#pragma once

// Where the top-right HUD boxes stand in overlay clip space, so what is laid
// out beside them (the effect shelf) keeps clear of them. GL-free.

#include "renderer/ui_rect.h"

// How far left the effect shelf may grow, clear of the screen's top centre.
inline float effect_shelf_left_limit() {
    return 0.27f;
}
