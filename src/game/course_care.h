#pragma once

// The marks on my place's ground in play: offline loaded from and kept in the
// save per place, each with its real-time expiry, as bodies are. Online there
// are none until the server keeps them (docs/todo/course_care.md part 7).

#include "game/game_state.h"
#include "game/shot_marks.h"

// On arriving at a place: offline its saved marks, unexpired; online none
// until the room's rows come.
void enter_place_marks(game_state& state);

// Each frame: the expired ones gone (offline, kept so in the save).
void update_place_marks(game_state& state);

// Offline: `made` numbered and joined to my place's marks, and saved with them.
void add_shot_marks(game_state& state, shot_marks made);

// Offline, each frame: my footprints in sand and my cart's ruts and tracks
// (game/movement_marks.h) joined to my place's marks. Online the server lays them.
void update_movement_marks(game_state& state);

// The marks a shot from `from` struck now plays against (ground_marks.h marks_for_record).
std::vector<ground_mark> marks_for_shot(const game_state& state, const glm::vec3& from);

// Whether my hands hold something to care for the course (care_rules.h).
bool holding_care_item(const game_state& state);
// Whether my hands are full: a flag or a course care item. Full hands address no ball.
bool hands_full(const game_state& state);
// Whether the sand bottle of `owner`'s cart is out of its holder, in my hands.
bool bottle_taken_from(const game_state& state, std::uint64_t owner);
// Whether the turf piece `id` is in someone's hands, so not drawn lying.
bool turf_piece_held(const game_state& state, std::uint64_t id);

// What F held does to care for the course here, on foot, or nullopt.
std::optional<care_action> my_care_action(const game_state& state);
// F held: begins it, or does it at once when it takes no time.
void begin_care_here(game_state& state);
// Each frame on foot: works on until it is done, given up when I walk off or
// there is nothing left to do it to.
void update_care_work(game_state& state, float dt);
// Does what my_care_action says, with Rule 8.1a's two strokes on my scored ball in play when
// it improved my lie, and course care XP (care_rules.h care_pays) for each
// mark, once for a pass of the rake. Offline only until the server keeps marks.
void handle_care_here(game_state& state);
