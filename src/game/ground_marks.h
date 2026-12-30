#pragma once

// What play leaves on the ground (divot holes, pitch marks, tyre ruts,
// footprints and craters in sand) and what a mark does to a ball that meets
// it. A mark never changes the ground's height: it changes how a lie is
// struck and how a ball rolls and lands there (its dent tilts the contact's
// normal, its turf rolls slower), through the one ground contact. A shot plays
// against the marks of its record, as they were when it was hit. Pure, shared
// with the server.

#include "game/game_tuning.h"
#include "physics/impact.h"
#include "physics/terrain.h"
#include "physics/turf_contact.h"

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

enum class mark_kind : std::uint8_t {
    divot_hole,    // turf struck out of fairway or rough
    filled_divot,  // a divot hole put right: with sand from the cart, or its turf back
    pitch_mark,    // a landing's dent in a green
    tyre_rut,      // a cart's wheel: on a green, in sand, or (wet, drawn only) elsewhere
    footprint,     // a step in sand
    sand_crater    // a ball landing in sand, or a club exploding it out
};

inline std::optional<mark_kind> mark_kind_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(mark_kind::sand_crater)
        ? std::optional<mark_kind>(static_cast<mark_kind>(index))
        : std::nullopt;
}

struct ground_mark {
    std::uint64_t id = 0;  // the row's online, a running count offline
    mark_kind kind = mark_kind::divot_hole;
    terrain_material ground = terrain_material::fairway;  // what it was made in
    glm::vec3 centre{0.0f};  // on the ground
    float yaw = 0.0f;        // the way its length runs
    float length = 0.0f;     // world units, as its centre
    float width = 0.0f;
    float depth = 0.0f;
    std::int64_t made_at_ms = 0;  // shared clock; drawn and met from then
    std::int64_t expires_at_ms = 0;
    std::uint64_t account = 0;  // who made it; 0 offline
    bool torn = false;          // a tyre rut whose wheel slid, tearing the turf rather than pressing it
};

// A divot's turf: where it landed, its size, whether it came out in one piece
// (a whole piece can be picked up and put back; a broken one is clods).
struct turf_piece {
    std::uint64_t id = 0;
    glm::vec3 from{0.0f};  // where it was struck out
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float length = 0.0f;
    float width = 0.0f;
    bool whole = false;
    std::int64_t made_at_ms = 0;  // when it lands
    std::int64_t expires_at_ms = 0;
    bool carried = false;      // in someone's hands (game/care_rules.h)
    std::uint64_t holder = 0;  // whose: their account online, 0 offline
};

// A bunker's rake: lying where it was last put, or carried.
struct lying_rake {
    std::uint64_t id = 0;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool carried = false;
    std::uint64_t holder = 0;
};

// Everything on one place's ground. Offline the save keeps it per place,
// each with its real-time expiry, as it keeps bodies; online the room's rows.
struct place_marks {
    std::vector<ground_mark> marks;
    std::vector<turf_piece> pieces;
    std::vector<lying_rake> rakes;
    std::uint64_t next_id = 1;  // offline: the next mark's or piece's id
};

// Whether a mark of this kind in `ground` changes play: tyre tracks off
// greens and sand are only drawn.
bool mark_in_play(const ground_mark& mark);

// How far below the ground the mark's dent is at `position` (metres), 0 outside it.
float mark_depth_at(const ground_mark& mark, const glm::vec3& position);

// The deepest mark in play at `position`, if any.
const ground_mark* mark_at(const std::vector<ground_mark>& marks, const glm::vec3& position);

// `ground` with its normal tilted by the dents of the marks in play there.
terrain_sample marked_ground(const terrain_sample& ground, const std::vector<ground_mark>& marks);

// How `surface` takes the ball inside `mark`: a green's roll slower, sand
// plugging from slower landings.
turf marked_turf(const turf& surface, const ground_mark& mark, const marks_tuning& tuning);

// A strike from a ball lying in `mark`: out of a divot hole the ground takes
// club speed and the face meets the ball lower; a filled divot is thin sand;
// sand marks sit the ball down, the explosion keeping less speed and spin.
struct marked_strike {
    delivery swing;
    lie_contact contact;
};
marked_strike strike_from_mark(const delivery& swing, const lie_contact& contact, const ground_mark& mark,
                               const game_tuning& tuning);

// How long a mark of `kind` made in `ground` lies, in seconds, while `rain`
// (0..1) falls: rain wears sand marks away.
float mark_life_seconds(mark_kind kind, terrain_material ground, float rain, const marks_tuning& tuning);

// The marks of `marks` there at `at_ms` (made, not yet expired) within the
// record's radius of `from`, the nearest record_max, nearest first.
std::vector<ground_mark> marks_for_record(const std::vector<ground_mark>& marks, const glm::vec3& from, std::int64_t at_ms,
                                          const game_tuning& tuning);

// `marks` without those expired by `now_ms`.
std::vector<ground_mark> unexpired_marks(std::vector<ground_mark> marks, std::int64_t now_ms);
std::vector<turf_piece> unexpired_pieces(std::vector<turf_piece> pieces, std::int64_t now_ms);

// `marks` with `added` joined, the oldest dropped beyond place_max.
std::vector<ground_mark> with_marks(std::vector<ground_mark> marks, const std::vector<ground_mark>& added,
                                    const marks_tuning& tuning);
