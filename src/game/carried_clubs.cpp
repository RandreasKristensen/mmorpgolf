#include "game/carried_clubs.h"

#include "game/bag_handling.h"
#include "game/game_state.h"
#include "game/golf_bag.h"
#include "game/left_club_play.h"
#include "game/mode_dispatch.h"
#include "game/world_sounds.h"

#include <algorithm>

const club_definition* club_in_hand(const game_state& state) {
    return state.selected_club < state.clubs.size() ? &state.clubs[state.selected_club] : nullptr;
}

club_inventory my_carried_clubs(const game_state& state) {
    const auto* held = club_in_hand(state);
    const auto found = held ? std::find(state.carried_clubs.begin(), state.carried_clubs.end(), held->id)
                           : state.carried_clubs.end();
    return {state.carried_clubs, static_cast<std::size_t>(found - state.carried_clubs.begin())};
}

int my_club_capacity(const game_state& state) {
    return carried_club_capacity(total_skill_level(state.skills, active_progress(state).skills), state.tuning.player.club_carry);
}

void apply_carried_clubs(game_state& state, const club_inventory& clubs) {
    const std::string id = held_club_id(clubs);
    const auto found = std::find_if(state.clubs.begin(), state.clubs.end(), [&](const auto& club) { return club.id == id; });
    const std::size_t selected = static_cast<std::size_t>(found - state.clubs.begin());
    // A club swap forgets the kept setup; laying spares or picking them up keeps it.
    if (selected != state.selected_club) { state.kept_setup.reset(); }
    state.carried_clubs = clubs.carried;
    state.selected_club = selected;
}

void switch_carried_club(game_state& state, const int steps) {
    if (steps == 0 || state.mode != game_mode::walking || state.handling) { return; }
    const club_inventory before = my_carried_clubs(state);
    const club_inventory after = cycle_carried_club(before, steps);
    if (same_inventory(before, after)) { return; }
    apply_carried_clubs(state, after);
    record_carried_club_selected(state, held_club_id(after));
}

bool take_bag_club(game_state& state, const std::string& id, const std::size_t replacement) {
    if (!bag_in_reach(state) || find_club(state.clubs, id) == nullptr || my_club_left_down(state, id)) { return false; }
    const auto choice = choose_bag_club(my_carried_clubs(state), id, replacement, my_club_capacity(state));
    if (!choice) { return false; }
    apply_carried_clubs(state, choice->clubs);
    record_club_taken(state, id, replacement);
    push_audio_event(state, audio_event_type::club_change, bag_position(state));
    start_club_swap(state, choice->returned, choice->taken);
    return true;
}
