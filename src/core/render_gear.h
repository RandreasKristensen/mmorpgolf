#pragma once

// Carts and bags in a frame (core/render_frame.h): every cart, standing,
// going over or lying where it fell (physics/cart_fall.h), each in its
// owner's paint (game/gear_paint.h) with the bags strapped on it, my bag set
// down, and a bag or club being handled (game/bag_handling.h), mine or
// another's, on its way with the golfer's figure reaching for it. GL-free.

#include "game/game_state.h"
#include "game/golf_cart.h"
#include "game/prop_loader.h"
#include "renderer/dap_pose.h"
#include "renderer/render_data.h"
#include "renderer/swing_club.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <string>
#include <vector>

// How each cart sat on the ground in the last frame: a cart that has not
// moved sits as it did, so its wheels' ground queries are not made again.
// Each remembers what its fit was for; a change in any of it fits it again.
struct cart_fit_memo {
    struct entry {
        std::uint64_t owner = 0;
        glm::vec3 position{0.0f};
        float yaw = 0.0f;
        cart_condition condition = cart_condition::upright;
        std::optional<glm::quat> lying;
        std::string model;
        render_cart fit;
    };
    std::vector<entry> entries;
    // Each carried club's head as drawn, by its model and loft (core/render_held.h).
    std::map<std::pair<std::string, float>, club_fit> club_heads;
    std::uint64_t revision = 0;  // game_state::static_anchors' and terrain_render_revision, combined, when built
};

// Every cart with the bags strapped on it, and my bag set down or handled.
// `me` is my figure on foot (it reaches while I handle my bag), if drawn.
// `scripted_carts` are drawn and remembered like another player's: the
// benchmark's crowd (core/benchmark_driver.h); a real frame has none.
void add_carts_and_bags(render_data& data, const game_state& game, const prop_catalog& props, render_remote_avatar* me,
                        cart_fit_memo& fits, const std::vector<cart_in_world>& scripted_carts = {});

// Every figure at a wheel (mine, and others' at their own cart's) holding
// that cart's wheel as drawn in `data.carts`.
// `hand` is the golfer's hand (renderer/dap_pose.h).
void hold_wheels(render_data& data, const prop_catalog& props, const dap_hand_size& hand);
// Every seated figure's wrists resting on its seat back's top, should it look
// back (render_remote_avatar::seat_back_wrists), on its cart as drawn.
void reach_seat_backs(render_data& data, const prop_catalog& props);
// Every figure lifting a tipped cart or pushing one holding its roof's edge as drawn in
// `data.carts` (render_remote_avatar::push_hands), turned to its hands.
void grip_cart_roofs(render_data& data, const prop_catalog& props);

// `owner`'s bag (`bag_model`) or club being handled as `handling` has it:
// what moves, into data.handled_props, and `figure` (theirs) reaching for it.
void add_handling(render_data& data, render_remote_avatar& figure, const game_state& game, const bag_handling& handling,
                  std::uint64_t owner, const std::string& bag_model, const prop_catalog& props, cart_fit_memo& fits);

// The model of the bag `account` (0: me) has equipped.
std::string bag_model_of(const game_state& game, std::uint64_t account);

// Looking into my bag, the club the cursor (overlay clip space) picks: each
// head at rest or empty opening (`heads`, seen through `view_proj` on a picture `aspect` wide
// for its height) holds a square zone round it out to where the next head's
// begins, so the zones tile the bag with no gaps and never move as a club
// lifts; `held` (the highlighted club) keeps the cursor across a border until
// another head is clearly nearer. None off the bag.
std::optional<std::size_t> bag_club_at(const glm::mat4& view_proj, const std::vector<std::pair<std::size_t, glm::vec3>>& heads,
                                       const glm::vec2& cursor, float aspect, std::optional<std::size_t> held);

// The clubs standing in `account`'s bag (0: me): every club less those carried
// and laid down; mine lifted as I look into it (game/bag_view.h).
std::vector<render_bag_club> bag_clubs_of(const game_state& game, std::uint64_t account);
