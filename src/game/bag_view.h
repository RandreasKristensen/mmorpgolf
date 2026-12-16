#pragma once

// My bag looked into (F at it, game/golf_bag.h): one club head per club in bag
// order, the highlighted one lifted a little out. The wheel, W and S or the
// arrows move along them; with the cursor, free while it is open, the club
// whose head is under it is highlighted (core/render_gear.h bag_club_at).
// F or a left click swaps the marked carried club by default; marking the
// free slot explicitly adds another. Move the mark in the club display
// (A and D, the left and right arrows, or Shift+wheel), and a club already
// carried goes back. Q still checks the watch; E selects a carried club,
// independently of the swap mark. Clicking a carry row marks its slot;
// right-clicking a carried row puts that club back directly. Clubs laid
// down elsewhere are not in the bag. Changes keep it open; Esc closes it. Movement waits while it is
// open. The choice is game state; the camera's ease and the lift are
// presentation (core/render_frame.h, renderer/bag_batch.h).

#include <cstddef>

struct game_state;
struct game_input;

struct bag_look {
    std::size_t highlighted = 0;  // a club, by its index in the bag order
    std::size_t replacement = 0;  // the carried slot to replace, or a free slot to add
    float open_seconds = 0.0f;    // since it opened: the camera's ease
    float lift_seconds = 0.0f;    // since the highlight moved: the club's lift
};

void open_bag_view(game_state& state);
// While it is open: its input, and true (the input was its).
bool update_bag_view(game_state& state, const game_input& input, float dt);

// Whether club `index` stands in my bag: neither carried nor laid down.
bool club_in_my_bag(const game_state& state, std::size_t index);
// How far the view has turned to look into the bag, 0 to 1, eased.
float bag_view_ease(const game_state& state);
// How far club `index` is lifted out of my bag, 0 to 1, eased.
float bag_club_lift(const game_state& state, std::size_t index);
