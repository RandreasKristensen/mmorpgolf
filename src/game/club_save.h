#pragma once

// The required clubs object in an offline save. Whole records only; duplicate
// ids, invalid selections and a club both carried and left refuse the save.
#include "game/club_holdings.h"
#include "game/json_util.h"

std::optional<club_holdings> parse_club_holdings(const json& value);
json club_holdings_to_json(const club_holdings& clubs);
