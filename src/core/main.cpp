#include "core/app.h"
#include "core/startup_options.h"

#include <SDL3/SDL.h>

#include <optional>
#include <string>
#include <vector>

namespace {
// SDL_getenv may return the same buffer on every call (it does on Windows),
// so each value is copied before the next is read.
struct environment_value {
    std::optional<std::string> value;
    explicit environment_value(const char* name) {
        if (const char* raw = SDL_getenv(name)) {
            value = raw;
        }
    }
    const char* c_str() const { return value ? value->c_str() : nullptr; }
};
}

int main(int argc, char** argv) {
    // The only place the environment and command line are read. Parsing
    // itself is pure and unit tested; see core/startup_options.h and
    // docs/performance.md.
    const std::vector<std::string> arguments(argv + (argc > 0 ? 1 : 0), argv + argc);
    const environment_value vsync("MMORPGOLF_VSYNC");
    const environment_value course("MMORPGOLF_COURSE");
    const environment_value window("MMORPGOLF_WINDOW");
    const environment_value screenshot("MMORPGOLF_SCREENSHOT");
    const environment_value game_time("MMORPGOLF_GAME_TIME");
    const environment_value server("MMORPGOLF_SERVER");
    const environment_value database("MMORPGOLF_DB");
    const environment_value weather("MMORPGOLF_WEATHER");
    const environment_value god("MMORPGOLF_GOD");
    const environment_value tour("MMORPGOLF_TOUR");
    const environment_value benchmark("MMORPGOLF_BENCHMARK");
    const environment_value duration("MMORPGOLF_BENCHMARK_MS");
    const environment_value reverse("MMORPGOLF_BENCHMARK_REVERSE");
    const environment_value photos("MMORPGOLF_PHOTOS");
    const environment_value photos_out("MMORPGOLF_PHOTOS_OUT");
    const startup_options startup = with_online_options(
        with_tour_option(
            with_weather_options(
                with_game_time(
                    with_review_options(parse_startup_options(vsync.c_str(), course.c_str()), window.c_str(), screenshot.c_str()),
                    game_time.c_str()),
                weather.c_str(), god.c_str()),
            tour.c_str()),
        server.c_str(), database.c_str(), arguments);

    const auto options = with_photo_options(with_benchmark_options(startup, benchmark.c_str(), duration.c_str(), reverse.c_str()),
                                            photos.c_str(), photos_out.c_str());
    app game;
    if (!game.init(options)) {
        return 1;
    }

    const bool ok = !options.photos_spec.empty()         ? game.run_photos(options)
        : options.benchmark_directory.empty()            ? (game.run(), true)
                                                         : game.run_benchmark(options);
    game.shutdown();
    return ok ? 0 : 1;
}
