#include "core/vcr_frame.h"

#include "game/text_ids.h"

#include <cmath>
#include <string>

namespace {
constexpr int seconds_per_day = 24 * 60 * 60;
constexpr int hours_per_half_day = 12;
}

std::string clock_time_text(const text_assets& text, const double game_day, const double utc_offset_hours) {
    const double local = game_day + utc_offset_hours / 24.0;
    // To the nearest second first, so a pinned hour shows as that hour.
    const double seconds = std::round(local * static_cast<double>(seconds_per_day));
    const double date = std::floor(seconds / static_cast<double>(seconds_per_day));
    const int minute_of_day = static_cast<int>(seconds - date * static_cast<double>(seconds_per_day)) / 60;
    const int hour = minute_of_day / 60;
    const int minute = minute_of_day % 60;
    const int twelve_hour = hour % hours_per_half_day == 0 ? hours_per_half_day : hour % hours_per_half_day;
    const std::string minutes = (minute < 10 ? "0" : "") + std::to_string(minute);
    return format_text(text, text_clock_time,
                       {{"half", lookup_text(text, hour < hours_per_half_day ? text_clock_am : text_clock_pm)},
                        {"hour", std::to_string(twelve_hour)},
                        {"minute", minutes}});
}

std::string place_clock_text(const text_assets& text, const game_state& game, const sky_controls& controls,
                             const std::int64_t local_unix_ms) {
    return clock_time_text(text, course_game_day(game, controls, local_unix_ms), static_cast<double>(game.place.sky.utc_offset_hours));
}

render_vcr make_render_vcr(const vcr_signals& signals) {
    render_vcr vcr;
    vcr.tag = signals.in_menu || signals.touring ? vcr_tag::play : signals.paused ? vcr_tag::pause : vcr_tag::none;
    vcr.still_frame = !signals.in_menu && signals.paused;
    return vcr;
}
