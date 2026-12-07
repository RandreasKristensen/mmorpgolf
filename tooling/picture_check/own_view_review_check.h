#pragma once

// What I see of myself, for a person to compare before and after a change to
// how my figure, club, watch or bag is drawn: the course's first hole at noon
// through the game's own frame, from my eyes, over the ball with the driver,
// a 7-iron and the putter, my watch raised looking ahead and up, and looking
// into my bag. The scene before picture processing and the TV picture go to
// `out` as `<label>_<view>_scene|tv.bmp`.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <string>

struct own_view_review_options {
    std::string label;
    std::filesystem::path out;
};

bool run_own_view_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                         const std::string& asset_root, SDL_Window* window, const own_view_review_options& options);
