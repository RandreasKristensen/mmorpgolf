#include "game/condition_icons.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {
constexpr const char* parts[] = {"night", "dawn", "sunrise", "morning", "midday", "afternoon", "sunset", "dusk"};
constexpr float knots_per_meter_per_second = 1.943844f;
constexpr float knots_per_stripe = 3.0f;
constexpr int windsock_stripe_count = 5;
}

std::string part_of_day_icon(const std::string& part_key) {
    return "time_" + part_key.substr(part_key.rfind('.') + 1);
}

std::string weather_icon(const weather_kind kind, const bool sun_up) {
    if (!sun_up && kind == weather_kind::clear) { return "weather_clear_night"; }
    const weather_kind shown = !sun_up && kind == weather_kind::sun_shower ? weather_kind::light_rain : kind;
    return std::string("weather_") + weather_kind_name(shown);
}

int windsock_stripes(const float speed) {
    const int stripes = static_cast<int>(std::floor(speed * knots_per_meter_per_second / knots_per_stripe));
    return std::clamp(stripes, 0, windsock_stripe_count);
}

std::string wind_icon(const float speed) {
    return "wind_" + std::to_string(windsock_stripes(speed));
}

std::vector<std::string> condition_icon_ids() {
    std::vector<std::string> ids;
    for (const char* part : parts) { ids.push_back(std::string("time_") + part); }
    for (std::size_t i = 0; i < weather_kind_count; ++i) { ids.push_back(weather_icon(static_cast<weather_kind>(i), true)); }
    ids.push_back(weather_icon(weather_kind::clear, false));
    for (int stripes = 0; stripes <= windsock_stripe_count; ++stripes) { ids.push_back("wind_" + std::to_string(stripes)); }
    return ids;
}
