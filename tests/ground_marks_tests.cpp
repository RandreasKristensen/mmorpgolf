#include "doctest.h"

#include "core/render_marks.h"
#include "game/ball_lift.h"
#include "game/course_care.h"
#include "game/golf_cart.h"
#include "game/ground_marks.h"
#include "game/mode_dispatch.h"
#include "game/ground_marks_json.h"
#include "game/save_data.h"
#include "game/shot_marks.h"
#include "game/shot_simulation.h"
#include "physics/vector_math.h"

#include "test_support.h"

#include <algorithm>
#include <optional>
#include <string>

namespace {
const club_definition& club_labelled(const std::string& label) {
    const std::vector<club_definition>& clubs = shipped_content().clubs;
    return *std::find_if(clubs.begin(), clubs.end(), [&label](const club_definition& club) { return club.label == label; });
}

ground_mark rut_along_z(const terrain_material ground) {
    ground_mark rut;
    rut.kind = mark_kind::tyre_rut;
    rut.ground = ground;
    rut.yaw = 0.0f;  // runs along +Z
    rut.length = 2.0f;
    rut.width = 0.2f;
    rut.depth = 0.01f;
    rut.expires_at_ms = 1000;
    return rut;
}

terrain_sample flat_ground(const glm::vec3& point, const terrain_material material) {
    terrain_sample ground;
    ground.point = point;
    ground.material = material;
    ground.inside_surface = true;
    return ground;
}

// The first point on the line from hole 1's tee to its pin whose ground is `material`.
std::optional<glm::vec3> first_on_hole(const game_state& state, const terrain_material material) {
    const course_hole& hole = state.holes.front();
    for (int i = 1; i < 400; ++i) {
        const glm::vec3 point = hole.tee_position + (hole.pin_position - hole.tee_position) * (static_cast<float>(i) / 400.0f);
        const terrain_sample ground = sample_area(state.area, point);
        if (ground.material == material && ground.top_solid < 0 && lie_at(state.area, ground.point) != ball_lie::tee) {
            return ground.point;
        }
    }
    return std::nullopt;
}

shot_record record_from(const game_state& state, const club_definition& club, const glm::vec3& ball, const std::uint64_t seed,
                        const float backswing = 1.0f) {
    shot_setup setup = stock_swing(club, state.tuning, backswing);
    setup.ball_start = ball;
    setup.aim_angle = yaw_towards(ball, state.holes.front().pin_position);
    setup.shot_at = 1000;
    return shot_record{setup, seed, {}, {}};
}

shot_course dry_course(const game_state& state, const float wetness) {
    shot_course course = make_shot_course(state.area, 0, weather_state{}, state.place, {}, state.tuning);
    course.weather.wetness = wetness;
    return course;
}

const ground_mark* divot_of(const shot_marks& made) {
    const auto found = std::find_if(made.marks.begin(), made.marks.end(),
                                    [](const ground_mark& mark) { return mark.kind == mark_kind::divot_hole; });
    return found != made.marks.end() ? &*found : nullptr;
}
}

TEST_CASE("a rut's dent leans the ground towards its middle from either side, and nothing outside it") {
    const ground_mark rut = rut_along_z(terrain_material::green);
    const glm::vec3 left = yaw_left(yaw_direction(rut.yaw));
    const terrain_sample on_left = marked_ground(flat_ground(left * 0.05f, terrain_material::green), {rut});
    const terrain_sample on_right = marked_ground(flat_ground(-left * 0.05f, terrain_material::green), {rut});
    CHECK(glm::dot(on_left.normal, left) < -0.01f);
    CHECK(glm::dot(on_right.normal, left) > 0.01f);
    const terrain_sample beyond = marked_ground(flat_ground(left * 0.5f, terrain_material::green), {rut});
    CHECK(near(beyond.normal, glm::vec3(0.0f, 1.0f, 0.0f)));
}

TEST_CASE("a ball rolling along beside a rut on a green is pulled into it, slowed by its turf") {
    const game_tuning& tuning = shipped_content().tuning;
    const ground_mark rut = rut_along_z(terrain_material::green);
    const glm::vec3 left = yaw_left(yaw_direction(rut.yaw));
    ball_state ball;
    ball.radius = tuning.scale.ball_physics_radius_meters;
    ball.position = left * 0.05f + glm::vec3(0.0f, ball.radius, 0.0f);
    ball.velocity = glm::vec3(0.0f, 0.0f, 1.0f);
    ball.spin = glm::cross(world_up, ball.velocity) / ball.radius;
    // The flight step's gravity over the step, which the contact then turns along the ground.
    ball.velocity.y -= 9.80665f / 240.0f;
    const turf green = turf_for(terrain_material::green, 0.0f, 10.0f, tuning);
    const terrain_sample ground = flat_ground(glm::vec3(ball.position.x, 0.0f, ball.position.z), terrain_material::green);
    const turf_step plain = turf_contact(ball, ground, green, tuning.ball.settle_speed, 1.0f / 240.0f);
    const turf_step marked =
        turf_contact(ball, marked_ground(ground, {rut}), marked_turf(green, rut, tuning.marks), tuning.ball.settle_speed, 1.0f / 240.0f);
    CHECK(glm::dot(marked.ball.velocity, left) < glm::dot(plain.ball.velocity, left) - 1.0e-5f);
    CHECK(marked.ball.velocity.z < plain.ball.velocity.z);
}

TEST_CASE("tyre tracks off greens and sand are only drawn; every other mark plays") {
    CHECK(!mark_in_play(rut_along_z(terrain_material::fairway)));
    CHECK(mark_in_play(rut_along_z(terrain_material::green)));
    CHECK(mark_in_play(rut_along_z(terrain_material::bunker)));
    ground_mark divot = rut_along_z(terrain_material::fairway);
    divot.kind = mark_kind::divot_hole;
    CHECK(mark_in_play(divot));
    CHECK(mark_at({rut_along_z(terrain_material::fairway)}, glm::vec3(0.0f)) == nullptr);
}

TEST_CASE("a ball in a divot hole comes off slower than from the fairway; in a footprint the explosion keeps less") {
    const game_tuning& tuning = shipped_content().tuning;
    const club_definition& iron = club_labelled("7I");
    const shot_setup setup = stock_swing(iron, tuning, 1.0f);
    ball_on_lie fairway{ball_lie::fairway, {}, 0.0f};
    ball_on_lie in_divot = fairway;
    in_divot.mark = ground_mark{};
    in_divot.mark->kind = mark_kind::divot_hole;
    in_divot.mark->depth = 0.015f;
    const launch_conditions clean = club_strike(iron, setup, fairway, tuning).launch;
    const launch_conditions divot = club_strike(iron, setup, in_divot, tuning).launch;
    CHECK(divot.ball_speed < clean.ball_speed);

    const club_definition& wedge = club_labelled("SW");
    const shot_setup sand_setup = stock_swing(wedge, tuning, 0.8f, ball_lie::bunker);
    ball_on_lie sand{ball_lie::bunker, {}, 0.0f};
    ball_on_lie footprint = sand;
    footprint.mark = ground_mark{};
    footprint.mark->kind = mark_kind::footprint;
    footprint.mark->ground = terrain_material::bunker;
    CHECK(club_strike(wedge, sand_setup, footprint, tuning).launch.ball_speed <
          club_strike(wedge, sand_setup, sand, tuning).launch.ball_speed);
}

TEST_CASE("an iron from the fairway takes a divot ahead of the ball; the same shot takes the same divot") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const club_definition& iron = club_labelled("7I");
    const shot_record record = record_from(state, iron, *fairway, 7);
    const shot_course course = dry_course(state, 0.0f);
    const shot_result result = simulate_struck_shot(record, golfer_profile{}, course, state.tuning, state.clubs);
    const shot_marks made = marks_from_shot(record, result, iron, course, state.tuning);
    const ground_mark* divot = divot_of(made);
    REQUIRE(divot != nullptr);
    CHECK(glm::dot(divot->centre - *fairway, yaw_direction(record.setup.aim_angle)) > 0.0f);
    REQUIRE(made.pieces.size() == 1);
    CHECK(horizontal_distance(made.pieces.front().position, *fairway) >= state.tuning.marks.turf_throw_min_meters * 0.9f);
    const shot_marks again = marks_from_shot(record, result, iron, course, state.tuning);
    CHECK(near(divot_of(again)->centre, divot->centre));
    CHECK(again.pieces.front().whole == made.pieces.front().whole);
}

TEST_CASE("a putt and a half-swing chip take no divot; a divot is as wide as the clubhead, a steeper one shorter") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const shot_course course = dry_course(state, 0.0f);
    const shot_result none;
    CHECK(divot_of(marks_from_shot(record_from(state, club_labelled("P"), *fairway, 1), none, club_labelled("P"), course, state.tuning)) == nullptr);
    CHECK(divot_of(marks_from_shot(record_from(state, club_labelled("PW"), *fairway, 1, 0.3f), none, club_labelled("PW"), course,
                                   state.tuning)) == nullptr);
    const shot_marks five_marks =
        marks_from_shot(record_from(state, club_labelled("5I"), *fairway, 1), none, club_labelled("5I"), course, state.tuning);
    const ground_mark* five = divot_of(five_marks);
    const shot_marks wedge_marks =
        marks_from_shot(record_from(state, club_labelled("PW"), *fairway, 1), none, club_labelled("PW"), course, state.tuning);
    REQUIRE(five != nullptr);
    REQUIRE(divot_of(wedge_marks) != nullptr);
    const marks_tuning& marks = state.tuning.marks;
    CHECK(near(five->width, club_labelled("5I").spec.head_length_meters * marks.divot_width_share, 0.0001f));
    CHECK(near(divot_of(wedge_marks)->width, club_labelled("PW").spec.head_length_meters * marks.divot_width_share, 0.0001f));
    // The wedge comes down steeper, so for as deep a cut it runs shorter.
    CHECK(club_labelled("PW").spec.stock_attack_degrees < club_labelled("5I").spec.stock_attack_degrees);
    CHECK(divot_of(wedge_marks)->length < five->length);
}

TEST_CASE("a fat strike digs a deeper divot, a thin one a shallower one, and a very thin one none") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const club_definition& iron = club_labelled("7I");
    const auto divot_timed = [&](const float timing) {
        shot_record record = record_from(state, iron, *fairway, 3);
        record.setup.strike_timing = timing;
        const shot_marks made = marks_from_shot(record, shot_result{}, iron, dry_course(state, 0.0f), state.tuning);
        const ground_mark* divot = divot_of(made);
        return divot != nullptr ? std::optional<ground_mark>(*divot) : std::nullopt;
    };
    const std::optional<ground_mark> on_time = divot_timed(0.0f);
    const std::optional<ground_mark> fat = divot_timed(0.6f);
    const std::optional<ground_mark> thin = divot_timed(-0.5f);
    REQUIRE(on_time);
    REQUIRE(fat);
    REQUIRE(thin);
    CHECK(fat->depth > on_time->depth);
    CHECK(fat->length > on_time->length);
    CHECK(thin->depth < on_time->depth);
    CHECK(!divot_timed(-1.0f));
}

TEST_CASE("wet turf comes out whole more often than dry") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const club_definition& iron = club_labelled("8I");
    const shot_result none;
    int dry_whole = 0;
    int wet_whole = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed) {
        const shot_record record = record_from(state, iron, *fairway, seed);
        dry_whole += marks_from_shot(record, none, iron, dry_course(state, 0.0f), state.tuning).pieces.front().whole ? 1 : 0;
        wet_whole += marks_from_shot(record, none, iron, dry_course(state, 1.0f), state.tuning).pieces.front().whole ? 1 : 0;
    }
    CHECK(wet_whole > dry_whole + 60);
}

TEST_CASE("a hard landing on a green leaves a pitch mark, deeper on a soaked one; a gentle one none") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> green = first_on_hole(state, terrain_material::green);
    REQUIRE(green);
    shot_result landed;
    landed.trajectory = {*green};
    landed.duration = 1.0f;
    landed.events.push_back(shot_event{0.0f, shot_event_kind::land, terrain_material::green, 12.0f});
    const club_definition& putter = club_labelled("P");
    const shot_record record = record_from(state, putter, *green, 1);
    const auto pitch_depth = [&](const shot_result& result, const float wetness) {
        for (const ground_mark& mark : marks_from_shot(record, result, putter, dry_course(state, wetness), state.tuning).marks) {
            if (mark.kind == mark_kind::pitch_mark) {
                return mark.depth;
            }
        }
        return 0.0f;
    };
    CHECK(pitch_depth(landed, 0.0f) > 0.0f);
    CHECK(pitch_depth(landed, 1.0f) > pitch_depth(landed, 0.0f));
    shot_result gentle = landed;
    gentle.events.front().speed_mps = 2.0f;
    CHECK(pitch_depth(gentle, 0.0f) == 0.0f);
}

TEST_CASE("rain wears sand marks away sooner; a record keeps the nearest marks in play there at the shot") {
    const marks_tuning& tuning = shipped_content().tuning.marks;
    CHECK(mark_life_seconds(mark_kind::footprint, terrain_material::bunker, 1.0f, tuning) <
          mark_life_seconds(mark_kind::footprint, terrain_material::bunker, 0.0f, tuning));
    CHECK(mark_life_seconds(mark_kind::pitch_mark, terrain_material::green, 1.0f, tuning) ==
          mark_life_seconds(mark_kind::pitch_mark, terrain_material::green, 0.0f, tuning));

    std::vector<ground_mark> marks;
    for (int i = 0; i < 100; ++i) {
        ground_mark mark = rut_along_z(terrain_material::green);
        mark.id = static_cast<std::uint64_t>(i + 1);
        mark.centre = glm::vec3(static_cast<float>(i), 0.0f, 0.0f);
        mark.made_at_ms = i == 0 ? 5000 : 0;  // the nearest is made after the shot
        marks.push_back(mark);
    }
    const std::vector<ground_mark> kept = marks_for_record(marks, glm::vec3(0.0f), 500, shipped_content().tuning);
    REQUIRE(kept.size() == static_cast<std::size_t>(shipped_content().tuning.marks.record_max));
    CHECK(kept.front().id == 2);
    CHECK(unexpired_marks(marks, 1000).empty());
}

TEST_CASE("a place keeps at most place_max marks, dropping the oldest") {
    marks_tuning tuning = shipped_content().tuning.marks;
    tuning.place_max = 3;
    std::vector<ground_mark> added;
    for (int i = 0; i < 5; ++i) {
        ground_mark mark;
        mark.id = static_cast<std::uint64_t>(i + 1);
        mark.made_at_ms = i * 10;
        added.push_back(mark);
    }
    const std::vector<ground_mark> kept = with_marks({}, added, tuning);
    REQUIRE(kept.size() == 3);
    CHECK(kept.front().id == 3);
}

TEST_CASE("offline marks are saved per place and read back; an old save without them reads none") {
    save_data save;
    place_marks marks;
    marks.next_id = 9;
    ground_mark mark = rut_along_z(terrain_material::bunker);
    mark.id = 4;
    mark.centre = glm::vec3(1.0f, 2.0f, 3.0f);
    marks.marks.push_back(mark);
    turf_piece piece;
    piece.id = 5;
    piece.whole = true;
    piece.expires_at_ms = 99;
    marks.pieces.push_back(piece);
    save.ground_marks["course_a"] = marks;
    const std::optional<save_data> read = parse_save_data(save_data_to_json(save));
    REQUIRE(read);
    REQUIRE(read->ground_marks.count("course_a") == 1);
    const place_marks& back = read->ground_marks.at("course_a");
    CHECK(back.next_id == 9);
    REQUIRE(back.marks.size() == 1);
    CHECK(back.marks.front().kind == mark_kind::tyre_rut);
    CHECK(back.marks.front().ground == terrain_material::bunker);
    CHECK(near(back.marks.front().centre, mark.centre));
    REQUIRE(back.pieces.size() == 1);
    CHECK(back.pieces.front().whole);

    save_data old;
    std::string text = save_data_to_json(old);
    CHECK(parse_save_data(text)->ground_marks.empty());
}

TEST_CASE("an offline shot from the fairway leaves its divot on my place's ground and in my save") {
    game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const club_definition& iron = club_labelled("7I");
    const shot_record record = record_from(state, iron, *fairway, 3);
    const shot_course course = dry_course(state, 0.0f);
    add_shot_marks(state, marks_from_shot(record, shot_result{}, iron, course, state.tuning));
    REQUIRE(!state.marks.marks.empty());
    CHECK(state.marks.marks.front().id != 0);
    CHECK(state.save.ground_marks.count(state.place.id) == 1);
}

namespace {
ground_mark divot_hole_at(const glm::vec3& at, const std::uint64_t id) {
    ground_mark hole;
    hole.id = id;
    hole.kind = mark_kind::divot_hole;
    hole.ground = terrain_material::fairway;
    hole.centre = at;
    hole.length = 0.15f;
    hole.width = 0.06f;
    hole.depth = 0.015f;
    hole.expires_at_ms = 1000000;
    return hole;
}
}

TEST_CASE("a whole divot is picked up and put back in a divot hole; a broken one is not offered") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    place_marks marks;
    marks.marks.push_back(divot_hole_at(*fairway, 1));
    turf_piece piece;
    piece.id = 2;
    piece.position = *fairway + glm::vec3(0.3f, 0.0f, 0.0f);
    piece.whole = false;
    piece.expires_at_ms = 1000000;
    marks.pieces.push_back(piece);
    care_context golfer;
    golfer.position = piece.position + glm::vec3(0.0f, 0.0f, 3.0f);
    CHECK(!care_action_at(marks, state.area, golfer, state.tuning));
    golfer.position = piece.position;
    marks.pieces.front().whole = true;
    const std::optional<care_action> pick = care_action_at(marks, state.area, golfer, state.tuning);
    REQUIRE(pick);
    CHECK(pick->kind == care_action_kind::pick_up_turf);
    const std::optional<care_result> picked = apply_care_action(marks, state.area, golfer, *pick, 10, 0.0f, state.tuning);
    REQUIRE(picked);
    CHECK(picked->hands.holding == care_hold::turf);
    golfer.hands = picked->hands;
    golfer.position = *fairway;
    const std::optional<care_action> back = care_action_at(picked->marks, state.area, golfer, state.tuning);
    REQUIRE(back);
    CHECK(back->kind == care_action_kind::replace_divot);
    const std::optional<care_result> replaced = apply_care_action(picked->marks, state.area, golfer, *back, 20, 0.0f, state.tuning);
    REQUIRE(replaced);
    CHECK(replaced->marks.marks.empty());
    CHECK(replaced->marks.pieces.empty());
    CHECK(replaced->hands.holding == care_hold::none);
    CHECK(replaced->fixed.size() == 1);
}

TEST_CASE("the sand bottle comes only from a cart and fills a divot hole; a pitch mark is repaired, a green rut is not") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    const std::optional<glm::vec3> green = first_on_hole(state, terrain_material::green);
    REQUIRE(fairway);
    REQUIRE(green);
    place_marks marks;
    marks.marks.push_back(divot_hole_at(*fairway, 1));
    care_context golfer;
    golfer.position = *fairway + glm::vec3(3.0f, 0.0f, 0.0f);
    CHECK(!care_action_at(marks, state.area, golfer, state.tuning));
    golfer.holders = {cart_holder{7, 0.5f, true}};
    const std::optional<care_action> take = care_action_at(marks, state.area, golfer, state.tuning);
    REQUIRE(take);
    CHECK(take->kind == care_action_kind::take_bottle);
    CHECK(take->target == 7);
    const std::optional<care_result> taken = apply_care_action(marks, state.area, golfer, *take, 40, 0.0f, state.tuning);
    REQUIRE(taken);
    CHECK(taken->hands.holding == care_hold::sand_bottle);
    CHECK(taken->hands.item == 7);
    // It goes back only to the cart it came from, whose holder stands empty.
    golfer.hands = taken->hands;
    golfer.holders = {cart_holder{9, 0.4f, true}, cart_holder{7, 0.6f, false}};
    const std::optional<care_action> put_back = care_action_at(marks, state.area, golfer, state.tuning);
    REQUIRE(put_back);
    CHECK(put_back->kind == care_action_kind::return_bottle);
    CHECK(put_back->target == 7);
    golfer.holders = {cart_holder{9, 0.4f, true}};
    CHECK(!care_action_at(marks, state.area, golfer, state.tuning));
    golfer.holders.clear();
    golfer.position = *fairway;
    const std::optional<care_action> fill = care_action_at(marks, state.area, golfer, state.tuning);
    REQUIRE(fill);
    CHECK(fill->kind == care_action_kind::fill_divot);
    const std::optional<care_result> filled = apply_care_action(marks, state.area, golfer, *fill, 50, 0.0f, state.tuning);
    REQUIRE(filled);
    REQUIRE(filled->marks.marks.size() == 1);
    CHECK(filled->marks.marks.front().kind == mark_kind::filled_divot);

    place_marks on_green;
    ground_mark pitch = divot_hole_at(*green, 3);
    pitch.kind = mark_kind::pitch_mark;
    pitch.ground = terrain_material::green;
    ground_mark rut = pitch;
    rut.id = 4;
    rut.kind = mark_kind::tyre_rut;
    on_green.marks = {rut};
    care_context kneeling;
    kneeling.position = *green;
    CHECK(!care_action_at(on_green, state.area, kneeling, state.tuning));
    on_green.marks.push_back(pitch);
    const std::optional<care_action> repair = care_action_at(on_green, state.area, kneeling, state.tuning);
    REQUIRE(repair);
    CHECK(repair->kind == care_action_kind::repair_mark);
    CHECK(repair->target == 3);
}

TEST_CASE("Rule 8.1a: filling a divot hole by my ball or ahead on my line improves my lie; behind me or a pitch mark does not") {
    const marks_tuning& tuning = shipped_content().tuning.marks;
    const glm::vec3 ball(0.0f);
    const glm::vec3 target(0.0f, 0.0f, 100.0f);
    CHECK(improves_lie({divot_hole_at(glm::vec3(0.5f, 0.0f, 0.0f), 1)}, ball, target, tuning, 1.0f));
    CHECK(improves_lie({divot_hole_at(glm::vec3(0.0f, 0.0f, 4.0f), 1)}, ball, target, tuning, 1.0f));
    CHECK(!improves_lie({divot_hole_at(glm::vec3(0.0f, 0.0f, -4.0f), 1)}, ball, target, tuning, 1.0f));
    CHECK(!improves_lie({divot_hole_at(glm::vec3(3.0f, 0.0f, 4.0f), 1)}, ball, target, tuning, 1.0f));
    ground_mark pitch = divot_hole_at(glm::vec3(0.2f, 0.0f, 0.0f), 1);
    pitch.kind = mark_kind::pitch_mark;
    pitch.ground = terrain_material::green;
    CHECK(!improves_lie({pitch}, ball, target, tuning, 1.0f));
    CHECK(care_pays(divot_hole_at(ball, 1), 0, 10));
    ground_mark mine = divot_hole_at(ball, 1);
    mine.made_at_ms = 10;
    CHECK(!care_pays(mine, 0, 10));
}

TEST_CASE("a cart ruts a green in a few segments that play; on dry fairway it leaves nothing") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> green = first_on_hole(state, terrain_material::green);
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(green);
    REQUIRE(fairway);
    const weather_state dry;
    const course_hole& hole = state.holes.front();
    const float yaw = yaw_towards(hole.tee_position, hole.pin_position);
    const glm::vec3 ahead = yaw_direction(yaw);
    const auto drive_from = [&](const glm::vec3& start, const int steps) {
        mark_trail trail;
        std::vector<ground_mark> made;
        for (int i = 0; i < steps; ++i) {
            const glm::vec3 at = start + ahead * (0.1f * static_cast<float>(i));
            trail_step step = tyres_step(trail, state.area, at, yaw, glm::vec2(ahead.x, ahead.z) * 3.0f, my_cart_spec(state), 0, dry,
                                         state.tuning);
            trail = step.trail;
            made.insert(made.end(), step.marks.begin(), step.marks.end());
        }
        return made;
    };
    const std::vector<ground_mark> ruts = drive_from(*green, 100);
    REQUIRE(!ruts.empty());
    CHECK(ruts.size() <= 12);
    CHECK(std::all_of(ruts.begin(), ruts.end(), [](const ground_mark& m) { return m.kind == mark_kind::tyre_rut && mark_in_play(m); }));
    CHECK(drive_from(*fairway, 40).empty());
}

TEST_CASE("what I hold hangs at my right side; my cart keeps a sand bottle in its holder") {
    game_state state = started_hole();
    state.care = care_hands{care_hold::rake, 1};
    render_data data;
    add_ground_marks(data, state);
    const glm::vec3 right = -yaw_left(yaw_direction(state.player.yaw));
    const auto rake_at_my_side = std::any_of(data.turf_pieces.begin(), data.turf_pieces.end(), [&](const render_turf_piece& piece) {
        return piece.paint == ground_box_paint::rake && horizontal_distance(piece.position, state.player.position) < 0.5f &&
               glm::dot(piece.position - state.player.position, right) > 0.1f;
    });
    CHECK(rake_at_my_side);
    const auto bottle_on_cart = std::any_of(data.turf_pieces.begin(), data.turf_pieces.end(), [&](const render_turf_piece& piece) {
        return piece.paint == ground_box_paint::sand_bottle &&
               horizontal_distance(piece.position, sand_bottle_spot(state.cart.pose.position, state.cart.pose.yaw, state.tuning.cart)) < 0.01f;
    });
    CHECK(bottle_on_cart == own_cart(state));

    // Taken from my cart, its holder stands empty.
    state.care = care_hands{care_hold::sand_bottle, 0};
    render_data taken;
    add_ground_marks(taken, state);
    const auto still_on_cart = std::any_of(taken.turf_pieces.begin(), taken.turf_pieces.end(), [&](const render_turf_piece& piece) {
        return piece.paint == ground_box_paint::sand_bottle &&
               horizontal_distance(piece.position, sand_bottle_spot(state.cart.pose.position, state.cart.pose.yaw, state.tuning.cart)) < 0.01f;
    });
    CHECK(!still_on_cart);
}

TEST_CASE("an iron takes a divot from rough, heavy rough and a grass tee, but none from a practice mat") {
    const game_state state = started_hole();
    const club_definition& iron = club_labelled("7I");
    const shot_course course = dry_course(state, 0.0f);
    for (const terrain_material material : {terrain_material::rough, terrain_material::heavy_rough}) {
        std::optional<glm::vec3> at;
        for (int x = -60; x <= 60 && !at; ++x) {
            for (int z = -60; z <= 400 && !at; z += 2) {
                const glm::vec3 point = state.holes.front().tee_position + glm::vec3(static_cast<float>(x), 0.0f, static_cast<float>(z));
                const terrain_sample ground = sample_area(state.area, point);
                if (ground.material == material && ground.top_solid < 0 && lie_at(state.area, ground.point) != ball_lie::tee) {
                    at = ground.point;
                }
            }
        }
        if (!at && material == terrain_material::heavy_rough) {
            continue;  // the fixture may have none
        }
        REQUIRE(at);
        CHECK(divot_of(marks_from_shot(record_from(state, iron, *at, 1), shot_result{}, iron, course, state.tuning)) != nullptr);
    }
    REQUIRE(!state.area.tee_boxes.empty());
    for (tee_box box : state.area.tee_boxes) {
        const glm::vec3 on_box = sample_area(state.area, box.center).point;
        const bool divot = divot_of(marks_from_shot(record_from(state, iron, on_box, 1), shot_result{}, iron, course, state.tuning)) != nullptr;
        CHECK(divot == box.grass);
    }
    // The same tee laid as a practice mat takes nothing.
    game_state matted = state;
    matted.area.tee_boxes.front().grass = false;
    const glm::vec3 on_mat = sample_area(matted.area, matted.area.tee_boxes.front().center).point;
    CHECK(divot_of(marks_from_shot(record_from(matted, iron, on_mat, 1), shot_result{}, iron, dry_course(matted, 0.0f), matted.tuning)) ==
          nullptr);
}

TEST_CASE("holding F by the cup repairs a pitch mark before it takes the flag out") {
    game_state state = started_hole();
    const glm::vec3 cup = state.area.cups.front().centre;
    state.player.position = cup + glm::vec3(0.6f, 0.0f, 0.0f);
    state.player.position.y = terrain_height(state.area, state.player.position);
    ground_mark pitch = divot_hole_at(state.player.position, 99);
    pitch.kind = mark_kind::pitch_mark;
    pitch.ground = terrain_material::green;
    pitch.length = pitch.width = 0.04f;
    state.marks.marks = {pitch};
    REQUIRE(my_care_action(state));
    state.ball_holding = ball_hold{};
    for (int i = 0; i < 240; ++i) {
        update_ball_hold(state, held_f_input(), 1.0f / 60.0f);
    }
    CHECK(state.marks.marks.empty());
    CHECK(state.flags_out.empty());
}

TEST_CASE("divots and pitch marks are as big as their shots make them") {
    const game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    const std::optional<glm::vec3> green = first_on_hole(state, terrain_material::green);
    REQUIRE(fairway);
    REQUIRE(green);
    const club_definition& iron = club_labelled("7I");
    float smallest = 1.0e9f;
    float largest = 0.0f;
    for (std::uint64_t seed = 1; seed <= 40; ++seed) {
        const shot_marks made = marks_from_shot(record_from(state, iron, *fairway, seed), shot_result{}, iron, dry_course(state, 0.0f), state.tuning);
        REQUIRE(divot_of(made) != nullptr);
        smallest = std::min(smallest, divot_of(made)->length);
        largest = std::max(largest, divot_of(made)->length);
    }
    CHECK(largest > smallest * 1.3f);

    const auto pitch_of = [&](const float speed) {
        shot_result landed;
        landed.trajectory = {*green - glm::vec3(0.0f, 0.0f, 1.0f), *green};
        landed.duration = 1.0f;
        landed.events.push_back(shot_event{1.0f, shot_event_kind::land, terrain_material::green, speed});
        for (const ground_mark& mark : marks_from_shot(record_from(state, club_labelled("P"), *green, 1), landed, club_labelled("P"),
                                                       dry_course(state, 0.0f), state.tuning).marks) {
            if (mark.kind == mark_kind::pitch_mark) {
                return mark;
            }
        }
        return ground_mark{};
    };
    const ground_mark soft = pitch_of(8.0f);
    const ground_mark hard = pitch_of(18.0f);
    CHECK(soft.width > 0.0f);
    CHECK(hard.width > soft.width);
    CHECK(hard.length > hard.width);
    // Even the hardest landing dents no more than the ball's own size.
    const float ball = 2.0f * state.tuning.scale.ball_physics_radius_meters;
    CHECK(pitch_of(60.0f).length <= ball);
}

TEST_CASE("a divot is drawn as much bigger than real as the drawn club head, still starting at the ball") {
    game_state state = started_hole();
    const std::optional<glm::vec3> fairway = first_on_hole(state, terrain_material::fairway);
    REQUIRE(fairway);
    const club_definition& iron = club_labelled("7I");
    const shot_record record = record_from(state, iron, *fairway, 3);
    const shot_marks made = marks_from_shot(record, shot_result{}, iron, dry_course(state, 0.0f), state.tuning);
    const ground_mark* divot = divot_of(made);
    REQUIRE(divot != nullptr);
    ground_mark made_now = *divot;
    made_now.made_at_ms = shot_unix_ms(state);
    made_now.expires_at_ms = made_now.made_at_ms + 60000;
    state.marks.marks = {made_now};
    state.player.position = *fairway;
    render_data data;
    add_ground_marks(data, state);
    const std::vector<glm::vec3>& soil = data.ground_marks.triangles[0][static_cast<std::size_t>(ground_paint::soil)];
    REQUIRE(!soil.empty());
    const glm::vec3 ahead = yaw_direction(divot->yaw);
    float nearest = 1.0e9f;
    float farthest = -1.0e9f;
    for (const glm::vec3& corner : soil) {
        const float along = glm::dot(horizontal(corner - record.setup.ball_start), ahead);
        nearest = std::min(nearest, along);
        farthest = std::max(farthest, along);
    }
    const float scale = state.tuning.scale.ball_visual_radius_meters / state.tuning.scale.ball_physics_radius_meters;
    CHECK(near(farthest - nearest, scale * divot->length, 0.01f));
    CHECK(near(nearest, 0.0f, 0.01f));
}
