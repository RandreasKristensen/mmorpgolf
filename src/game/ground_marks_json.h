#pragma once

// The save's form of each place's marks and turf (game/ground_marks.h): one
// entry per place. An entry or mark that does not read whole is dropped, not
// the save.

#include "game/ground_marks.h"
#include "game/json_util.h"

#include <map>
#include <string>

std::map<std::string, place_marks> place_marks_from_json(const json& root);
json place_marks_to_json(const std::map<std::string, place_marks>& places);
