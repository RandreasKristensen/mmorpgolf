#pragma once

// Pushing my cart (owner, 2026-12-21): standing at its front or back end
// (within cart.push_reach of that end's middle, facing it), F held for
// cart.push_hold_seconds braces against it and W pushes it away from that end, from behind forwards and from in
// front backwards, up to cart.push_speed_mps while I walk with it; letting go
// of W stops the push, of F ends it. Never from the sides. On any ground
// (owner, 2026-12-28), though it is for bunkers: up a bunker's side soft
// sand's rolling resistance and the slope beat its motor, so it is stuck
// until pushed far enough out to drive. With my bag on it in reach too, a
// tap of F opens the bag: F let go before it braced (cart_brace).
// Who can push is who can stand a tipped cart up (game/cart_righting.h):
// offline one golfer of cart.lone_right_strength_level Strength. Online is
// not built yet.

#include "game/game_state.h"

#include <optional>

// The end of my cart I stand at to push: how far from its middle,
// and which way a push moves the cart along its heading (+1 forwards).
struct cart_push_end {
    float distance = 0.0f;
    float way = 1.0f;
};
std::optional<cart_push_end> cart_push_end_here(const game_state& state);

// Whether I am strong enough to push alone (offline) or at all.
bool can_push_cart(const game_state& state);

// F pressed at its end: braces against it once held long enough.
void start_cart_push(game_state& state);

// Seconds I have been braced against it, hands on it; none while F is only just held.
std::optional<float> braced_seconds(const game_state& state);

// Each frame: braced while F is held, pushing in fixed steps while W is held
// too and I am at its end; `released` is F let go this frame.
void update_cart_push(game_state& state, bool brace_held, bool released, bool walking_on, float dt);
