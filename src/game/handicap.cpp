#include "game/handicap.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>

namespace {
constexpr double meters_per_yard = 0.9144;
constexpr double standard_slope = 113.0;
constexpr int min_slope = 55;
constexpr int max_slope = 155;
constexpr int full_round_holes = 18;
constexpr int nine_holes = 9;
constexpr double shortest_nine_yards = 1500.0;
// USGA Course Rating System: yardage ratings over 18 holes, and the men's
// Slope Rating from the bogey and scratch ratings.
constexpr double scratch_yards_a_stroke = 220.0;
constexpr double scratch_base = 40.9;
constexpr double bogey_yards_a_stroke = 160.0;
constexpr double bogey_base = 50.7;
constexpr double slope_factor = 5.381;
// Net double bogey (Rule 3.1b), and par plus five without a Handicap Index.
constexpr int net_double_bogey = 2;
constexpr int most_over_par_unhandicapped = 5;
// The expected 18-hole Score Differential for a Handicap Index, our straight
// line through WHS's expected-score table (Rule 5.1b).
constexpr double expected_per_index = 1.04;
constexpr double expected_base = 2.4;
// Exceptional Score Reduction (Rule 5.9), tenths.
constexpr int exceptional_by = 70;
constexpr int very_exceptional_by = 100;
constexpr int exceptional_reduction = 10;
constexpr int very_exceptional_reduction = 20;

double yards(const rated_hole& hole) {
    return static_cast<double>(hole.length_m) / meters_per_yard;
}

double share_of_round(const std::size_t holes) {
    return static_cast<double>(holes) / full_round_holes;
}

// The bogey golfer's expected strokes over par on `hole`: how much it asks of
// the golfers who receive strokes.
double bogey_over_par(const rated_hole& hole) {
    return yards(hole) / bogey_yards_a_stroke + bogey_base / full_round_holes - static_cast<double>(hole.par);
}

// The strokes `handicap` gives on the hole of `index` of `holes`; a plus
// handicap gives them back from the easiest hole on.
int strokes_received(const int handicap, const int index, const int holes) {
    const int strokes = std::abs(handicap);
    const bool extra = handicap >= 0 ? index <= strokes % holes : index > holes - strokes % holes;
    const int received = strokes / holes + (extra ? 1 : 0);
    return handicap >= 0 ? received : -received;
}

// Rule 5.2a: how many of the lowest differentials count, and the adjustment,
// by how many there are.
struct counted_lowest {
    int lowest = 0;
    int adjustment_tenths = 0;
};
counted_lowest lowest_counted(const int scores) {
    if (scores <= 3) return {1, -20};
    if (scores == 4) return {1, -10};
    if (scores == 5) return {1, 0};
    if (scores == 6) return {2, -10};
    if (scores <= 8) return {2, 0};
    if (scores <= 11) return {3, 0};
    if (scores <= 14) return {4, 0};
    if (scores <= 16) return {5, 0};
    if (scores <= 18) return {6, 0};
    if (scores == 19) return {7, 0};
    return {8, 0};
}
}

std::optional<course_rating> rate_course(const std::vector<rated_hole>& holes) {
    const std::size_t count = holes.size();
    if (count < static_cast<std::size_t>(nine_holes) || count > static_cast<std::size_t>(full_round_holes)) {
        return std::nullopt;
    }
    double length = 0.0;
    int par = 0;
    for (const rated_hole& hole : holes) {
        length += yards(hole);
        par += hole.par;
    }
    if (length < shortest_nine_yards * static_cast<double>(count) / nine_holes) {
        return std::nullopt;
    }
    const double scratch = length / scratch_yards_a_stroke + scratch_base * share_of_round(count);
    const double bogey = length / bogey_yards_a_stroke + bogey_base * share_of_round(count);
    const long slope = std::lround(slope_factor * (bogey - scratch) / share_of_round(count));
    return course_rating{static_cast<int>(std::lround(scratch * 10.0)), static_cast<int>(std::clamp<long>(slope, min_slope, max_slope)),
                         par, static_cast<int>(count)};
}

std::vector<int> stroke_indexes(const std::vector<rated_hole>& holes) {
    std::vector<std::size_t> order(holes.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(),
                     [&holes](const std::size_t a, const std::size_t b) { return bogey_over_par(holes[a]) > bogey_over_par(holes[b]); });
    std::vector<int> indexes(holes.size(), 0);
    for (std::size_t rank = 0; rank < order.size(); ++rank) {
        indexes[order[rank]] = static_cast<int>(rank) + 1;
    }
    return indexes;
}

int course_handicap(const int index_tenths, const course_rating& rating) {
    const double index = static_cast<double>(index_tenths) / 10.0;
    const double handicap = index * static_cast<double>(rating.slope) / standard_slope * share_of_round(static_cast<std::size_t>(rating.holes)) +
        (static_cast<double>(rating.rating_tenths) / 10.0 - static_cast<double>(rating.par));
    return static_cast<int>(std::lround(handicap));
}

std::optional<int> handicap_index(const std::vector<int>& differentials) {
    const std::size_t kept = std::min(differentials.size(), static_cast<std::size_t>(handicap_record_scores));
    if (kept < static_cast<std::size_t>(handicap_first_scores)) {
        return std::nullopt;
    }
    std::vector<int> latest(differentials.end() - static_cast<std::ptrdiff_t>(kept), differentials.end());
    std::sort(latest.begin(), latest.end());
    const counted_lowest counted = lowest_counted(static_cast<int>(kept));
    const int sum = std::accumulate(latest.begin(), latest.begin() + counted.lowest, 0);
    const long average = std::lround(static_cast<double>(sum) / counted.lowest);
    return std::min(static_cast<int>(average) + counted.adjustment_tenths, handicap_index_max_tenths);
}

std::vector<int> post_handicap_score(const std::vector<int>& differentials, const std::vector<rated_hole>& holes,
                                     const std::vector<int>& strokes) {
    const std::optional<course_rating> rating = rate_course(holes);
    if (!rating || strokes.size() != holes.size() ||
        std::any_of(strokes.begin(), strokes.end(), [](const int each) { return each <= 0; })) {
        return differentials;
    }
    const std::optional<int> index = handicap_index(differentials);
    const std::optional<int> handicap = index ? std::optional<int>(course_handicap(*index, *rating)) : std::nullopt;
    const std::vector<int> indexes = stroke_indexes(holes);
    int adjusted = 0;
    for (std::size_t i = 0; i < holes.size(); ++i) {
        const int most = handicap ? holes[i].par + net_double_bogey + strokes_received(*handicap, indexes[i], rating->holes)
                                  : holes[i].par + most_over_par_unhandicapped;
        adjusted += std::min(strokes[i], most);
    }
    const double played = standard_slope / static_cast<double>(rating->slope) *
        (static_cast<double>(adjusted) - static_cast<double>(rating->rating_tenths) / 10.0);
    const double expected_index = static_cast<double>(index.value_or(handicap_index_max_tenths)) / 10.0;
    const double expected = (expected_per_index * expected_index + expected_base) *
        (1.0 - share_of_round(static_cast<std::size_t>(rating->holes)));
    const int differential = static_cast<int>(std::lround((played + expected) * 10.0));

    std::vector<int> next = differentials;
    next.push_back(differential);
    if (next.size() > static_cast<std::size_t>(handicap_record_scores)) {
        next.erase(next.begin(), next.end() - handicap_record_scores);
    }
    const int below = index ? *index - differential : 0;
    const int reduction = below >= very_exceptional_by ? very_exceptional_reduction : (below >= exceptional_by ? exceptional_reduction : 0);
    for (int& each : next) {
        each -= reduction;
    }
    return next;
}
