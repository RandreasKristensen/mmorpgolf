#pragma once

// The settings search/status line, shared by drawing and mouse focus.
#include "renderer/ui_rect.h"

inline ui_rect settings_search_box() {
    return {glm::vec2(0.0f, 0.325f), glm::vec2(0.76f, 0.04f)};
}
