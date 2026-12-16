#pragma once

// A new course's acceptance sweep for picture faults, with no one playing: on
// each hole, eyes along the line of play and round the green look towards the
// flag, turned through many small steps, on an overcast day, a clear one, at a
// low sun and on a floodlit night, through the game's whole renderer with
// trees, ponds and the placed world. A view with a scene pixel that is not
// finite fails it and is written as a capture (renderer/scene_capture.h) to
// `out`, `<course>_<n>.json`, for --capture=<file> to draw again and say which
// part drew it. A view whose pixels are only past the smear's threshold (by
// day; at night the lit lamps are) may be the sun or the sky: it is written to
// `out/bright/` for a person to look into, and passes.

#include "check_support.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <optional>

struct blip_sweep_result {
    bool ran = false;
    long long views = 0;
    int faulty = 0;  // views with a pixel not finite (their captures kept up to a limit)
    int bright = 0;  // views written to bright/, only past the smear threshold
};

// `only_hole`: sweep just that hole (1-based).
blip_sweep_result run_blip_sweep(const check_course& course, const course_definition& definition, const game_content& content,
                                 const lighting_palette& palette, const std::string& asset_root, SDL_Window* window,
                                 const std::filesystem::path& out, std::optional<int> only_hole);
