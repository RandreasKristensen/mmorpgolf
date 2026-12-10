#pragma once

// The pixel icons (game/pixel_icon.h) a course card in the tee book shows for
// the time of day, the weather and the wind there, by icon id.

#include "game/weather.h"

#include <string>
#include <vector>

// "time_" and the part of the day of a hub.part.* text key (core/tee_book.h part_of_day_key).
std::string part_of_day_icon(const std::string& part_key);
// "weather_" and the kind's name. Without the sun up a clear sky shows the
// moon and a sun shower shows light rain: there is no rainbow without the sun.
std::string weather_icon(weather_kind kind, bool sun_up);
// A windsock's stripes standing out in a wind of `speed` m/s: one for each
// 3 knots, all five from 15 knots, as an airfield's windsock is made to.
int windsock_stripes(float speed);
// "wind_" and windsock_stripes.
std::string wind_icon(float speed);
// Every icon the cards can show, which the content must hold.
std::vector<std::string> condition_icon_ids();
