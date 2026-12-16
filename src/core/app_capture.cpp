#include "core/app.h"

#include "game/content_files.h"
#include "renderer/gl_loader.h"
#include "renderer/scene_capture.h"

#include <cmath>
#include <cstddef>
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

namespace {
// The game's pref directory's captures/, made if missing.
std::filesystem::path captures_directory() {
    char* pref = SDL_GetPrefPath("mmorpgolf", "mmorpgolf");
    const std::filesystem::path directory = std::filesystem::path(pref != nullptr ? pref : "") / "captures";
    SDL_free(pref);
    std::error_code made;
    std::filesystem::create_directories(directory, made);
    return directory;
}
}

scene_capture app::view_capture(const render_data& data) const {
    const sky_controls sky = shown_sky();
    const double local_day = course_game_day(game_, sky, game_.local_unix_ms) + static_cast<double>(game_.place.sky.utc_offset_hours) / 24.0;
    scene_capture capture;
    capture.course = game_.place.id;
    capture.eye = data.camera_position;
    capture.target = data.camera_target;
    capture.fov_degrees = data.camera_fov_degrees;
    capture.clock_seconds = data.clock_seconds;
    capture.hour = course_hour(game_, sky, game_.local_unix_ms);
    capture.date = static_cast<std::int64_t>(std::floor(local_day));
    capture.weather = weather_shown_.shown;
    capture.wind = data.weather.surface_wind;
    capture.magnification = data.show_rangefinder ? data.rangefinder_eyepiece.magnification : 0.0f;
    capture.scene_lines = renderer_.scene_lines();
    SDL_GetWindowSizeInPixels(window_.sdl_window(), &capture.window_width, &capture.window_height);
    return capture;
}

// Saved to <pref>/captures/capture_<time>: .json (the view, to draw again with
// mmorpgolf-picture-check --capture, and its faulty pixels) and .f32 (the scene
// before picture processing, RGB floats, bottom row first).
void app::capture_scene(const render_data& data) {
    const std::filesystem::path directory = captures_directory();
    const framebuffer& target = renderer_.scene_target();
    std::vector<glm::vec4> scene(static_cast<std::size_t>(target.width()) * static_cast<std::size_t>(target.height()));
    target.bind();
    glReadPixels(0, 0, target.width(), target.height(), GL_RGBA, GL_FLOAT, scene.data());
    framebuffer::bind_default();

    const hot_pixels found = find_hot_pixels(scene, target.width(), renderer_.camcorder_look(), data.lighting.exposure);
    json record = scene_capture_json(view_capture(data));
    record["scene_width"] = target.width();
    record["scene_height"] = target.height();
    record["hot_pixels"] = hot_pixels_json(found);
    const std::string stem = "capture_" + std::to_string(static_cast<long long>(std::time(nullptr)));
    std::vector<float> values;
    values.reserve(scene.size() * 3);
    for (const glm::vec4& pixel : scene) { values.insert(values.end(), {pixel.r, pixel.g, pixel.b}); }
    const std::string floats(reinterpret_cast<const char*>(values.data()), values.size() * sizeof(float));
    const bool saved = replace_text_file(directory / (stem + ".json"), record.dump(2) + "\n") &&
                       replace_text_file(directory / (stem + ".f32"), floats);
    SDL_Log("Capture %s %s: %d non-finite, %d past the smear threshold", (directory / stem).string().c_str(),
            saved ? "saved" : "NOT SAVED", found.non_finite, found.over_smear);
}

// A god mode capture of a fault is the view of the frame the check read,
// <pref>/captures/fault_<time>_<frame>.json; the scene's pixels are long gone,
// so it has no .f32.
void app::watch_scene_faults(const render_data& data) {
    if (const std::optional<std::uint64_t> frame = renderer_.checked_frame()) { scene_faults_.checked(*frame, view_capture(data)); }
    const double now = static_cast<double>(SDL_GetTicks()) / 1000.0;
    for (const scene_fault_reading& reading : renderer_.scene_fault_readings()) {
        const std::optional<scene_fault_report> report = scene_faults_.read(reading, now);
        if (!report) { continue; }
        SDL_Log("%s", scene_fault_log_line(*report).c_str());
        if (!god_.enabled || !report->view) { continue; }
        const std::string stem = "fault_" + std::to_string(static_cast<long long>(std::time(nullptr))) + "_" +
                                 std::to_string(static_cast<unsigned long long>(reading.frame));
        const std::filesystem::path file = captures_directory() / (stem + ".json");
        const bool saved = replace_text_file(file, scene_fault_capture_json(*report).dump(2) + "\n");
        SDL_Log("Scene fault capture %s %s", file.string().c_str(), saved ? "saved" : "NOT SAVED");
    }
}
