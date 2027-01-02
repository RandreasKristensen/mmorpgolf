#pragma once

// A cart path's bridges. The ground round a pond is cut down to its water, so
// a path that followed it over the bank would dive to the pond and climb out
// again, or lean along the shore. Where a path crosses water, or runs along a
// bank cut away under it, it is a deck instead: level across, its top
// straight from joint to joint, never under the ground or water below, and
// never steeper than cart_path.bridge_grade on its way down from the banks (on
// land that falls as fast itself, a little steeper, until it meets it). A
// kerb stands along its edge wherever going over would be a drop, its foot on
// the ground or the pond's floor, so nothing gets in under a deck. Pure.

#include "game/cart_path.h"
#include "physics/solid.h"

#include <vector>

// `paths` (laid on `area`'s ground, nothing standing on it) with their
// bridges' joints raised and marked.
std::vector<cart_path> raise_bridges(const play_area& area, std::vector<cart_path> paths, const game_tuning& tuning);

// The kerbs of `area`'s bridges: short boxes just past the decks' edges, open
// where another path joins and where the ground outside is a step away.
std::vector<solid> bridge_kerbs(const play_area& area, const game_tuning& tuning);

// Whether `thing` is a bridge's kerb rather than a path's top.
inline bool is_bridge_kerb(const solid& thing) {
    return thing.kind == solid_kind::path && thing.shape == solid_shape::box;
}

// What a cart stands on, for its picture: its kerbs hold it on a bridge, so
// neither their tops nor the drop past them is ground its wheels could be on.
struct cart_footing {
    terrain_sample under;    // the surface under the middle of its seat
    bool on_bridge = false;  // it, or an end of the cart, is over a deck
};
cart_footing cart_footing_at(const play_area& area, const glm::vec3& position, float yaw, const cart_tuning& cart);
// The height at `point`, by the cart: the surface there, or, past a kerb or a
// bridge's edge, the surface before it carried on.
float footing_height(const play_area& area, const cart_footing& footing, const glm::vec3& point, const cart_tuning& cart);
