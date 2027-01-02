#pragma once

// Putting the ground right, by hand (docs/gameplay_rules.md "Course care"):
// F held picks up a divot's turf in one piece and puts it back in a divot
// hole (any, roots down, as Rule 8.1a's definition allows), lays it down
// elsewhere; takes the sand bottle from a cart (unlimited, only on carts)
// and fills a divot hole, then puts it back in that cart's holder, which
// stands empty meanwhile; repairs a pitch mark or divot hole
// on a green (Rule 13.1c(2)); takes a bunker's rake, smooths the sand marks
// round where I look, and lays it down where there are none. One thing in the hands
// at a time, and none with a flag. Tyre ruts on a green only fade (owner,
// marks_tuning::tyre_repairable). Pure: offline and the server alike.

#include "game/game_tuning.h"
#include "game/ground_marks.h"
#include "game/play_area.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

enum class care_hold : std::uint8_t { none, turf, sand_bottle, rake };

// What a golfer holds to care for the course: the turf piece's or rake's id,
// or the owner of the cart the sand bottle came from (0: mine offline).
struct care_hands {
    care_hold holding = care_hold::none;
    std::uint64_t item = 0;
};

enum class care_action_kind : std::uint8_t {
    pick_up_turf,
    replace_divot,
    lay_turf,
    take_bottle,
    fill_divot,
    return_bottle,
    repair_mark,
    take_rake,
    rake_sand,
    lay_rake
};

struct care_action {
    care_action_kind kind = care_action_kind::pick_up_turf;
    std::uint64_t target = 0;  // the mark, piece or rake acted on; 0 for none
    float distance = 0.0f;     // from the golfer to it (world units); 0 for what is in hand
};

// What a golfer is on their knees or raking for: the action, done once they
// have been at it for `whole` seconds, where they stood when they began and
// where on the ground they work.
struct care_work {
    care_action action;
    float seconds = 0.0f;
    float whole = 0.0f;
    glm::vec3 from{0.0f};
    glm::vec3 at{0.0f};
};
// How long an action takes; 0 for one done at once.
float care_seconds(care_action_kind kind, const marks_tuning& tuning);

// A cart's sand bottle holder seen from a golfer.
struct cart_holder {
    std::uint64_t owner = 0;
    float distance = 0.0f;
    bool bottle_in = true;
};

// Where and how a golfer stands to act, and what is on the ground.
struct care_context {
    glm::vec3 position{0.0f};  // their feet
    float yaw = 0.0f;
    glm::vec3 aim{0.0f};  // where on the ground they look, within rake_aim_meters: what they rake round
    care_hands hands;
    std::uint64_t account = 0;  // 0 offline
    bool flag_in_hand = false;
    // Each upright cart's holder near enough to matter: whose cart, how far
    // (sand_bottle_spot), and whether its bottle is in it.
    std::vector<cart_holder> holders;
};

// Where a cart standing at `position` facing `yaw` keeps its sand bottle: the
// foot of the bottle in its holder (cart.sand_bottle_at), on the nose of its
// body on the driver's side, clear of the bags at the back.
glm::vec3 sand_bottle_spot(const glm::vec3& position, float yaw, const cart_tuning& tuning);

// Each bunker's rake as a place starts: rake_off_edge_meters outside its edge,
// along it, nearest its middle where no sand or water is. Touching zones are
// one bunker; one with no spot rake_spacing_meters from another's rake shares
// that one. Ids from 1.
std::vector<lying_rake> bunker_rakes(const play_area& area, const marks_tuning& tuning);

// What F held does for `golfer` here, or nullopt.
std::optional<care_action> care_action_at(const place_marks& marks, const care_context& golfer,
                                          const game_tuning& tuning);

// The ground and hands after `action`; `fixed` the marks it put right, for XP
// and Rule 8.1a; nullopt when F held there would not do it.
struct care_result {
    place_marks marks;
    care_hands hands;
    std::vector<ground_mark> fixed;
};
std::optional<care_result> apply_care_action(const place_marks& marks, const play_area& area, const care_context& golfer,
                                             const care_action& action, std::int64_t now_ms, float rain,
                                             const game_tuning& tuning);

// Rule 8.1a: whether putting `fixed` right improved the conditions for a ball
// at `ball` played towards `target`: within care_stance_meters of the ball,
// or ahead along its line within care_line_meters. Damage repaired on a
// green never does (Rule 13.1c(2)).
bool improves_lie(const std::vector<ground_mark>& fixed, const glm::vec3& ball, const glm::vec3& target,
                  const marks_tuning& tuning, float meters_per_world_unit);

// Whether putting `mark` right pays course care XP to `account`: a divot hole
// or raked sand always (owner); another mark not when it is their own made since their last
// stroke (`last_stroke_ms`).
bool care_pays(const ground_mark& mark, std::uint64_t account, std::int64_t last_stroke_ms);
