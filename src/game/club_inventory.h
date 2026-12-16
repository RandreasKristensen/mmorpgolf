#pragma once

// The clubs outside the bag and which one is in hand. Choices are value
// updates so offline play and reducers apply the same carrying rules.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct club_inventory {
    std::vector<std::string> carried;
    std::size_t selected = 0;
};

inline std::string held_club_id(const club_inventory& clubs) {
    return clubs.selected < clubs.carried.size() ? clubs.carried[clubs.selected] : std::string();
}

inline bool carrying_club(const club_inventory& clubs, const std::string& id) {
    return std::find(clubs.carried.begin(), clubs.carried.end(), id) != clubs.carried.end();
}

inline bool same_inventory(const club_inventory& a, const club_inventory& b) {
    return a.carried == b.carried && a.selected == b.selected;
}

struct club_choice {
    club_inventory clubs;
    std::string returned;
    std::string taken;
};

inline std::optional<club_choice> choose_bag_club(const club_inventory& clubs, const std::string& id,
    const std::size_t replacement, const int capacity) {
    if (id.empty() || capacity < 1 || capacity > 3 || clubs.carried.size() > static_cast<std::size_t>(capacity)) {
        return std::nullopt;
    }
    club_choice choice{clubs, {}, {}};
    const auto carried = std::find(choice.clubs.carried.begin(), choice.clubs.carried.end(), id);
    if (carried != choice.clubs.carried.end()) {
        const auto index = static_cast<std::size_t>(carried - choice.clubs.carried.begin());
        choice.returned = id;
        choice.clubs.carried.erase(carried);
        if (index < choice.clubs.selected) { --choice.clubs.selected; }
        choice.clubs.selected = choice.clubs.carried.empty() ? 0 :
            std::min(choice.clubs.selected, choice.clubs.carried.size() - 1);
    } else if (replacement >= choice.clubs.carried.size()) {
        if (replacement >= static_cast<std::size_t>(capacity)) {
            return std::nullopt;
        }
        choice.clubs.selected = choice.clubs.carried.size();
        choice.clubs.carried.push_back(id);
        choice.taken = id;
    } else {
        if (replacement >= choice.clubs.carried.size()) { return std::nullopt; }
        choice.returned = choice.clubs.carried[replacement];
        choice.clubs.carried[replacement] = id;
        choice.clubs.selected = replacement;
        choice.taken = id;
    }
    return choice;
}

inline club_inventory cycle_carried_club(const club_inventory& clubs, const int steps) {
    if (clubs.carried.empty()) { return clubs; }
    club_inventory next = clubs;
    const int count = static_cast<int>(clubs.carried.size());
    next.selected = static_cast<std::size_t>((static_cast<int>(clubs.selected) + steps % count + count) % count);
    return next;
}
