#pragma once

// The golfer's handicap, by the World Handicap System (2024 Rules of
// Handicapping). A course's Course Rating and Slope Rating come from its
// holes' lengths by the USGA Course Rating System's yardage ratings, before
// its obstacle values (docs/gameplay_rules.md "Handicap"). A finished round
// on a rated course posts a Score Differential; the Handicap Index follows
// from the latest 20. Values are kept in tenths, as WHS rounds them. Pure.

#include <optional>
#include <vector>

// The most recent Score Differentials a scoring record keeps (Rule 5.2).
inline constexpr int handicap_record_scores = 20;
// The fewest Score Differentials that give a Handicap Index (Rule 5.2a).
inline constexpr int handicap_first_scores = 3;
// The highest Handicap Index (Rule 5.3), and what a golfer without one plays off.
inline constexpr int handicap_index_max_tenths = 540;

// Owner departure from WHS Rule 2.1, which counts a round only when someone
// else can attest it: offline there is no one else, so every round counts.
inline constexpr bool offline_rounds_attested = true;

struct rated_hole {
    int par = 0;
    float length_m = 0.0f;  // tee to hole along the line of play
};

struct course_rating {
    int rating_tenths = 0;  // the scratch golfer's expected score
    int slope = 0;          // 55 to 155, 113 standard
    int par = 0;
    int holes = 0;
};

// nullopt for fewer than 9 holes, more than 18, or shorter than WHS's
// shortest rated course (1,500 yards for 9 holes, Appendix G).
std::optional<course_rating> rate_course(const std::vector<rated_hole>& holes);

// The holes' stroke indexes (1: hardest), each hole's.
std::vector<int> stroke_indexes(const std::vector<rated_hole>& holes);

// The Course Handicap for `index_tenths` on `rating` (Rule 6.1), whole strokes.
int course_handicap(int index_tenths, const course_rating& rating);

// The Handicap Index from a record's Score Differentials (Rule 5.2), tenths;
// nullopt before handicap_first_scores.
std::optional<int> handicap_index(const std::vector<int>& differentials);

// `differentials` (oldest first) with a round on `holes` posted: its
// Adjusted Gross Score (net double bogey a hole, Rule 3.1) turned into an
// 18-hole Score Differential (Rule 5.1; a 9 to 17-hole course adds the
// expected score for the holes it lacks), any Exceptional Score Reduction
// (Rule 5.9) applied, the latest handicap_record_scores kept. Unchanged for
// an unrated course or a hole not played (0 strokes).
std::vector<int> post_handicap_score(const std::vector<int>& differentials, const std::vector<rated_hole>& holes,
                                     const std::vector<int>& strokes);
