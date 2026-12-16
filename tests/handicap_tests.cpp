#include "doctest.h"

#include "game/handicap.h"
#include "game/progress_rules.h"
#include "game/save_data.h"

#include <cmath>
#include <vector>

namespace {
constexpr float meters_per_yard = 0.9144f;

std::vector<rated_hole> even_course(const int holes, const int par, const float total_yards) {
    return std::vector<rated_hole>(static_cast<std::size_t>(holes), rated_hole{par, total_yards / static_cast<float>(holes) * meters_per_yard});
}

int differential(const course_rating& rating, const int adjusted, const double expected = 0.0) {
    const double played = 113.0 / rating.slope * (adjusted - rating.rating_tenths / 10.0);
    return static_cast<int>(std::lround((played + expected) * 10.0));
}
}

TEST_CASE("a course is rated from its length by the USGA yardage ratings, nine holes on their own scale") {
    const std::optional<course_rating> full = rate_course(even_course(18, 4, 6500.0f));
    REQUIRE(full);
    CHECK(full->rating_tenths == 704);  // 6500 / 220 + 40.9
    CHECK(full->slope == 112);          // 5.381 x (6500 / 160 + 50.7 - 70.4)
    CHECK(full->par == 72);
    const std::optional<course_rating> nine = rate_course(even_course(9, 4, 3250.0f));
    REQUIRE(nine);
    CHECK(nine->rating_tenths == 352);
    CHECK(nine->slope == 112);
    CHECK(rate_course(even_course(18, 6, 12000.0f))->slope <= 155);
    // Too short to rate, too few or too many holes.
    CHECK(!rate_course(even_course(9, 3, 1200.0f)));
    CHECK(!rate_course(even_course(8, 4, 3000.0f)));
    CHECK(!rate_course(even_course(27, 4, 9000.0f)));
}

TEST_CASE("the hardest hole for a bogey golfer has stroke index 1") {
    const std::vector<rated_hole> holes{{5, 480.0f}, {4, 400.0f}, {3, 150.0f}};
    CHECK((stroke_indexes(holes) == std::vector<int>{2, 1, 3}));
}

TEST_CASE("the Handicap Index takes the lowest of the latest differentials, with Rule 5.2a's adjustments") {
    CHECK(!handicap_index({}));
    CHECK(!handicap_index({150, 160}));
    CHECK(handicap_index({200, 150, 180}) == 130);
    CHECK(handicap_index({200, 150, 180, 170}) == 140);
    CHECK(handicap_index({200, 150, 180, 170, 210, 160}) == 145);
    std::vector<int> twenty;
    for (int i = 0; i < 25; ++i) {
        twenty.push_back(i * 10);
    }
    // Only the latest 20 (50 to 240), and the lowest 8 of those.
    CHECK(handicap_index(twenty) == 85);
    CHECK(handicap_index({700, 700, 700}) == handicap_index_max_tenths);
    CHECK(handicap_index({-20, -30, -10}) == -50);
}

TEST_CASE("a posted round counts each hole at most net double bogey") {
    const std::vector<rated_hole> holes = even_course(18, 4, 6500.0f);
    const course_rating rating = *rate_course(holes);
    // Without a Handicap Index a hole counts at most par plus five.
    const std::vector<int> posted = post_handicap_score({}, holes, std::vector<int>(18, 12));
    REQUIRE(posted.size() == 1U);
    CHECK(posted[0] == differential(rating, 18 * 9));

    // An index of 8.0 gives a Course Handicap of 6: a stroke on the six hardest holes.
    const std::vector<int> record{100, 100, 100};
    REQUIRE(course_handicap(*handicap_index(record), rating) == 6);
    const std::vector<int> handicapped = post_handicap_score(record, holes, std::vector<int>(18, 10));
    REQUIRE(handicapped.size() == 4U);
    CHECK(handicapped.back() == differential(rating, 6 * 7 + 12 * 6));
}

TEST_CASE("a nine-hole round adds the expected score for the nine it lacks") {
    const std::vector<rated_hole> holes = even_course(9, 4, 3250.0f);
    const course_rating rating = *rate_course(holes);
    const std::vector<int> posted = post_handicap_score({}, holes, std::vector<int>(9, 5));
    REQUIRE(posted.size() == 1U);
    CHECK(posted[0] == differential(rating, 45, (1.04 * 54.0 + 2.4) / 2.0));
}

TEST_CASE("an exceptional score lowers the whole record, and only the latest 20 are kept") {
    const std::vector<rated_hole> holes = even_course(18, 4, 6500.0f);
    const std::vector<int> record{150, 150, 150};  // index 13.0
    const std::vector<int> posted = post_handicap_score(record, holes, std::vector<int>(18, 4));  // about 1.6
    REQUIRE(posted.size() == 4U);
    CHECK(posted[0] == 150 - 20);
    const std::vector<int> full(20, 150);
    CHECK(post_handicap_score(full, holes, std::vector<int>(18, 5)).size() == 20U);
}

TEST_CASE("a round on an unrated course, or with a hole not played, posts nothing") {
    CHECK((post_handicap_score({120}, even_course(9, 3, 1200.0f), std::vector<int>(9, 3)) == std::vector<int>{120}));
    std::vector<int> strokes(18, 5);
    strokes[4] = 0;
    CHECK((post_handicap_score({120}, even_course(18, 4, 6500.0f), strokes) == std::vector<int>{120}));
}

TEST_CASE("a finished round posts only when attested, and the save keeps the record") {
    const std::vector<rated_hole> holes = even_course(9, 4, 3250.0f);
    round_state round;
    for (int i = 0; i < 9; ++i) {
        round.strokes.push_back(5);
    }
    round.current_hole_index = 9;
    const save_data before;
    CHECK(apply_round_handicap(before, holes, round, false).handicap_differentials.empty());
    const save_data after = apply_round_handicap(before, holes, round, offline_rounds_attested);
    REQUIRE(after.handicap_differentials.size() == 1U);
    round.strokes[3].reset();
    CHECK(apply_round_handicap(before, holes, round, true).handicap_differentials.empty());

    const std::optional<save_data> read = parse_save_data(save_data_to_json(after));
    REQUIRE(read);
    CHECK(read->handicap_differentials == after.handicap_differentials);
}
