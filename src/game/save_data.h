#pragma once

// The offline save (one JSON file per slot). Online progress never goes here.
// A save of any version from oldest_readable_save_version on reads: a field
// added since reads as its default, so adding one keeps players' progress and
// needs no new version. A change old saves cannot be read through (a field
// renamed, retyped or given a new meaning) bumps current_save_version and,
// only by the owner's decision, oldest_readable_save_version; a save it
// leaves behind is backed up, never overwritten.

#include "game/fallen_body.h"
#include "game/ground_marks.h"
#include "game/club_holdings.h"
#include "game/golfer.h"
#include "game/loadout.h"
#include "game/progression.h"
#include "game/statistics.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

inline constexpr int current_save_version = 13;
inline constexpr int oldest_readable_save_version = 12;

struct repeatable_collectible_state {
    int claim_count = 0;
    // save_data::holes_completed when last claimed; nullopt when never claimed
    // (or claimed before save version 6, which had no hole counter).
    std::optional<int> claimed_at_holes_completed;
};

struct save_data {
    int version = current_save_version;
    club_holdings clubs;
    std::vector<std::string> completed_course_ids;
    // Holes finished over the save's lifetime; the clock for collectible cooldowns.
    int holes_completed = 0;
    skill_progression skills;  // uncapped XP (v9); older saves read as they are
    std::vector<std::string> collected_ids;
    std::map<std::string, repeatable_collectible_state> repeatable_collectibles;
    std::vector<std::string> world_flags;
    // What is equipped (v7); a slot left empty, or naming no item of its
    // kind, takes the default when the game starts (fitted_loadout).
    loadout equipped;
    // The golfer's natural shape (v8), picked before the save's first round.
    std::optional<natural_shape> natural;
    // My body, or bodies, lying where I was knocked out (v10), each in its
    // place and until its real-time expiry: dropped once expired.
    std::vector<fallen_body> bodies;
    // What play left on each place's ground (game/ground_marks.h), by place
    // id, each mark until its real-time expiry: dropped once expired.
    std::map<std::string, place_marks> ground_marks;
    // Offline's own statistics, achievements earned, the title worn and the
    // rounds played (v11;
    // game/statistics.h, game/achievements.h). Empty title: none.
    golfer_statistics statistics;
    std::vector<std::string> achievements;
    std::string title;
    std::vector<played_round> rounds;  // every round played, oldest first (v11)
    // The handicap's Score Differentials in tenths, the latest
    // handicap_record_scores, oldest first (v13; game/handicap.h).
    std::vector<int> handicap_differentials;
};

// Saves from oldest_readable_save_version to current_save_version read, as
// the current version. load_save preserves unreadable files.
std::optional<save_data> parse_save_data(const std::string& text);
std::string save_data_to_json(const save_data& save);
