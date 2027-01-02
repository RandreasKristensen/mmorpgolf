#include "game/course_care.h"

#include "game/flag_play.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "game/rangefinder.h"
#include "game/text_ids.h"
#include "game/world_word.h"
#include "physics/vector_math.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
void keep_in_save(game_state& state) {
    if (state.play != play_mode::offline || state.place.id.empty()) {
        return;
    }
    if (state.marks.marks.empty() && state.marks.pieces.empty()) {
        state.save.ground_marks.erase(state.place.id);
    } else {
        state.save.ground_marks[state.place.id] = state.marks;
    }
}
}

void enter_place_marks(game_state& state) {
    state.marks = place_marks{};
    state.care = care_hands{};
    state.care_work.reset();
    if (state.play != play_mode::offline) {
        return;
    }
    const auto saved = state.save.ground_marks.find(state.place.id);
    if (saved != state.save.ground_marks.end()) {
        state.marks = saved->second;
    }
    // Leaving put down whatever was in hand where it was, and every rake back by its bunker.
    for (turf_piece& piece : state.marks.pieces) {
        piece.carried = false;
    }
    state.marks.rakes = bunker_rakes(state.area, state.tuning.marks);
    update_place_marks(state);
}

void update_place_marks(game_state& state) {
    const std::int64_t now = shot_unix_ms(state);
    const std::size_t marks = state.marks.marks.size();
    const std::size_t pieces = state.marks.pieces.size();
    state.marks.marks = unexpired_marks(std::move(state.marks.marks), now);
    state.marks.pieces = unexpired_pieces(std::move(state.marks.pieces), now);
    if (state.marks.marks.size() != marks || state.marks.pieces.size() != pieces) {
        keep_in_save(state);
    }
}

void add_shot_marks(game_state& state, shot_marks made) {
    if (state.play != play_mode::offline) {
        return;
    }
    for (ground_mark& mark : made.marks) {
        mark.id = state.marks.next_id++;
    }
    for (turf_piece& piece : made.pieces) {
        piece.id = state.marks.next_id++;
    }
    state.marks.marks = with_marks(std::move(state.marks.marks), made.marks, state.tuning.marks);
    state.marks.pieces.insert(state.marks.pieces.end(), made.pieces.begin(), made.pieces.end());
    keep_in_save(state);
}

namespace {
void add_marks(game_state& state, std::vector<ground_mark> made) {
    if (made.empty()) {
        return;
    }
    for (ground_mark& mark : made) {
        mark.id = state.marks.next_id++;
    }
    state.marks.marks = with_marks(std::move(state.marks.marks), made, state.tuning.marks);
    keep_in_save(state);
}
}

void update_movement_marks(game_state& state) {
    if (is_online(state) || state.area.ground.vertices.empty()) {
        return;
    }
    const std::int64_t now = shot_unix_ms(state);
    // Walking with a rake smooths its golfer's own steps behind them.
    if (on_foot(state) && state.care.holding != care_hold::rake) {
        trail_step step = footprints_step(state.foot_trail, state.area, state.player.position, state.player.yaw, now, state.weather,
                                          state.tuning);
        state.foot_trail = step.trail;
        add_marks(state, std::move(step.marks));
    } else {
        state.foot_trail.last_print.reset();
    }
    if (own_cart(state) && state.cart.motion.condition == cart_condition::upright) {
        trail_step step = tyres_step(state.cart_trail, state.area, state.cart.pose.position, state.cart.motion.yaw,
                                     state.cart.motion.velocity, my_cart_spec(state), now, state.weather, state.tuning);
        state.cart_trail = step.trail;
        add_marks(state, std::move(step.marks));
    }
}

std::vector<ground_mark> marks_for_shot(const game_state& state, const glm::vec3& from) {
    return marks_for_record(state.marks.marks, from, shot_unix_ms(state), state.tuning);
}

bool holding_care_item(const game_state& state) {
    return state.care.holding != care_hold::none;
}

bool hands_full(const game_state& state) {
    return carrying_flag(state) || holding_care_item(state);
}

bool bottle_taken_from(const game_state& state, const std::uint64_t owner) {
    return state.care.holding == care_hold::sand_bottle && state.care.item == owner;
}

bool turf_piece_held(const game_state& state, const std::uint64_t id) {
    const auto found = std::find_if(state.marks.pieces.begin(), state.marks.pieces.end(),
                                    [id](const turf_piece& piece) { return piece.id == id; });
    return found != state.marks.pieces.end() && found->carried;
}

namespace {
// Walking this far from where I began gives up what I was putting right.
constexpr float care_leave_meters = 0.5f;

// Where on the ground I look, no further off than the rake is swung to.
glm::vec3 care_aim(const game_state& state) {
    const glm::vec3 look = first_person_look(state);
    const float furthest = state.tuning.marks.rake_aim_meters / state.tuning.scale.meters_per_world_unit;
    const float eye = first_person_eye(state).y - state.player.position.y;
    const float level = glm::length(horizontal(look));
    const float off = look.y < 0.0f ? std::min(furthest, eye * level / -look.y) : furthest;
    return state.player.position + yaw_direction(view_yaw(state)) * off;
}

care_context my_care_context(const game_state& state) {
    care_context golfer;
    golfer.position = state.player.position;
    golfer.yaw = state.player.yaw;
    golfer.aim = state.care_work ? state.care_work->at : care_aim(state);
    golfer.hands = state.care;
    golfer.account = my_flag_account(state);
    golfer.flag_in_hand = carrying_flag(state);
    for (const cart_in_world& cart : carts_in_world(state)) {
        if (cart.condition == cart_condition::upright && !cart.driven) {
            const float distance =
                horizontal_distance(sand_bottle_spot(cart.pose.position, cart.pose.yaw, state.tuning.cart), state.player.position);
            golfer.holders.push_back(cart_holder{cart.owner, distance, !bottle_taken_from(state, cart.owner)});
        }
    }
    return golfer;
}
}

std::optional<care_action> my_care_action(const game_state& state) {
    // Online course care waits for its server rows (docs/todo/course_care.md part 7).
    if (is_online(state) || !on_foot(state) || state.mode != game_mode::walking) {
        return std::nullopt;
    }
    return care_action_at(state.marks, my_care_context(state), state.tuning);
}

void begin_care_here(game_state& state) {
    const std::optional<care_action> action = my_care_action(state);
    if (!action || state.care_work) {
        return;
    }
    const float whole = care_seconds(action->kind, state.tuning.marks);
    if (whole <= 0.0f) {
        handle_care_here(state);
        return;
    }
    care_work work{*action, 0.0f, whole, state.player.position, care_aim(state)};
    for (const ground_mark& mark : state.marks.marks) {
        if (action->kind != care_action_kind::take_rake && mark.id == action->target) {
            work.at = mark.centre;
        }
    }
    for (const lying_rake& rake : state.marks.rakes) {
        if (action->kind == care_action_kind::take_rake && rake.id == action->target) {
            work.at = rake.position;
        }
    }
    state.care_work = work;
}

void update_care_work(game_state& state, const float dt) {
    if (!state.care_work) {
        return;
    }
    const std::optional<care_action> still = my_care_action(state);
    const care_work& work = *state.care_work;
    if (!still || still->kind != work.action.kind || still->target != work.action.target ||
        horizontal_distance(state.player.position, work.from) > care_leave_meters / state.tuning.scale.meters_per_world_unit) {
        state.care_work.reset();
        return;
    }
    state.care_work->seconds += dt;
    if (work.seconds >= work.whole) {
        handle_care_here(state);
        state.care_work.reset();
    }
}

void handle_care_here(game_state& state) {
    const std::optional<care_action> action = my_care_action(state);
    if (!action) {
        return;
    }
    const care_context golfer = my_care_context(state);
    const std::int64_t now = shot_unix_ms(state);
    const std::optional<care_result> done =
        apply_care_action(state.marks, state.area, golfer, *action, now, state.weather.rain, state.tuning);
    if (!done) {
        return;
    }
    state.marks = done->marks;
    state.care = done->hands;
    keep_in_save(state);
    if (state.ball && state.ball->kind == ball_kind::scored && state.ball->place == ball_place::at_rest && state.ball->hole &&
        *state.ball->hole < state.area.cups.size() &&
        improves_lie(done->fixed, state.ball->position, state.area.cups[*state.ball->hole].centre, state.tuning.marks,
                     state.tuning.scale.meters_per_world_unit)) {
        state.ball->strokes += 2;
        push_world_word(state, text_hud_care_penalty, state.player.position);
    }
    const auto paid = static_cast<std::size_t>(std::count_if(done->fixed.begin(), done->fixed.end(), [&](const ground_mark& mark) {
        return care_pays(mark, golfer.account, state.last_stroke_ms);
    }));
    // A pass of the rake clears many marks and pays as one.
    const std::size_t payments = action->kind == care_action_kind::rake_sand ? std::min<std::size_t>(paid, 1) : paid;
    for (std::size_t i = 0; i < payments; ++i) {
        record_care_xp(state);
    }
}
