#include "game/left_club_play.h"

#include "game/carried_clubs.h"
#include "game/game_state.h"
#include "game/left_clubs.h"
#include "game/mode_dispatch.h"

#include <algorithm>

namespace {
std::uint64_t room_here(const game_state& state) {
    return state.online.room ? state.online.room->room_id : 0;
}

bool mine(const game_state& state, const std::uint64_t account) {
    return account == state.online.account_id;
}

// Offline the save's, all places; online mine in this room.
std::vector<left_club> my_left_clubs(const game_state& state) {
    if (!is_online(state)) {
        return state.save.clubs.left;
    }
    std::vector<left_club> clubs;
    for (const auto& [id, row] : state.online.left_clubs) {
        if (mine(state, row.account_id) && row.room_id == room_here(state)) {
            clubs.push_back(left_club{row.club_id, state.place.id, row.position, row.yaw});
        }
    }
    return clubs;
}
}

bool my_club_left_down(const game_state& state, const std::string& club_id) {
    if (!is_online(state)) {
        return std::any_of(state.save.clubs.left.begin(), state.save.clubs.left.end(),
                           [&](const left_club& club) { return club.club_id == club_id; });
    }
    return std::any_of(state.online.left_clubs.begin(), state.online.left_clubs.end(), [&](const auto& row) {
        return mine(state, row.second.account_id) && row.second.club_id == club_id;
    });
}

std::vector<left_club> my_left_clubs_here(const game_state& state) {
    std::vector<left_club> here;
    for (const left_club& club : my_left_clubs(state)) {
        if (club.place_id == state.place.id) { here.push_back(club); }
    }
    return here;
}

std::vector<lying_club> clubs_lying_here(const game_state& state) {
    std::vector<lying_club> lying;
    // Mine picked up and waiting for the row are in my hands, not on the ground.
    const auto carried = [&](const std::string& id) {
        return std::find(state.carried_clubs.begin(), state.carried_clubs.end(), id) != state.carried_clubs.end();
    };
    if (!is_online(state)) {
        for (const left_club& club : my_left_clubs_here(state)) { lying.push_back({0, club}); }
        return lying;
    }
    for (const auto& [id, row] : state.online.left_clubs) {
        if (row.room_id != room_here(state) || (mine(state, row.account_id) && carried(row.club_id))) { continue; }
        lying.push_back({mine(state, row.account_id) ? 0 : row.account_id,
                         left_club{row.club_id, state.place.id, row.position, row.yaw}});
    }
    return lying;
}

void lay_spare_clubs(game_state& state) {
    const club_inventory clubs = my_carried_clubs(state);
    if (clubs.carried.size() < 2) {
        return;
    }
    const laid_clubs laid = ::lay_spare_clubs(clubs, state.place.id, state.player.position, state.player.yaw, state.area,
                                              state.tuning.player.club_carry);
    apply_carried_clubs(state, laid.clubs);
    record_clubs_laid(state, laid.laid);
}

std::optional<float> left_clubs_in_reach(const game_state& state) {
    if (state.ride || state.carried_clubs.size() >= static_cast<std::size_t>(my_club_capacity(state))) {
        return std::nullopt;
    }
    std::optional<float> nearest;
    for (const left_club& club : my_left_clubs_here(state)) {
        if (carrying_club(my_carried_clubs(state), club.club_id) ||
            !left_club_in_reach(club, state.place.id, state.player.position, state.tuning.player.club_carry)) {
            continue;
        }
        const float distance = horizontal_distance(club.position, state.player.position);
        nearest = nearest ? std::min(*nearest, distance) : distance;
    }
    return nearest;
}

void pick_up_left_clubs(game_state& state) {
    const std::vector<left_club> left = my_left_clubs(state);
    const picked_clubs picked = ::pick_up_left_clubs(my_carried_clubs(state), left, state.place.id, state.player.position,
                                                     my_club_capacity(state), state.tuning.player.club_carry);
    if (picked.taken.empty()) {
        return;
    }
    apply_carried_clubs(state, picked.clubs);
    record_clubs_picked(state, picked.taken);
}
