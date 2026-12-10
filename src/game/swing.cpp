#include "game/swing.h"

#include <algorithm>

swing_tempo swing_tempo_for(const club_definition& club, const swing_tuning& tuning) {
    if (club.club_class == "putter") {
        return swing_tempo{tuning.putt_backswing_seconds, tuning.putt_downswing_seconds, tuning.putt_follow_seconds,
                           tuning.finish_hold_seconds, {}};
    }
    return full_swing_tempo(tuning);
}

swing_tempo full_swing_tempo(const swing_tuning& tuning) {
    return swing_tempo{tuning.backswing_seconds, tuning.downswing_seconds, tuning.follow_seconds, tuning.finish_hold_seconds,
                       tuning.finish_by_backswing};
}

float swing_impact_seconds(const swing_tempo& tempo) {
    return tempo.back_seconds + tempo.down_seconds;
}

float swing_club_raise(const float elapsed, const float backswing, const swing_tempo& tempo) {
    if (elapsed <= 0.0f) {
        return 0.0f;
    }
    if (elapsed < tempo.back_seconds) {
        // Easing out of address and into the top.
        const float t = elapsed / tempo.back_seconds;
        return backswing * t * t * (3.0f - 2.0f * t);
    }
    const float after = elapsed - tempo.back_seconds - tempo.down_seconds;
    if (after < 0.0f) {
        const float down = tempo.down_seconds > 0.0f ? (elapsed - tempo.back_seconds) / tempo.down_seconds : 1.0f;
        // Gathering speed all the way down.
        return backswing * (1.0f - down * down);
    }
    // Through the ball at speed, slowing into the finish.
    const float through = tempo.follow_seconds > 0.0f ? std::min(1.0f, after / tempo.follow_seconds) : 1.0f;
    const float finish = tempo.finish.points.empty() ? backswing : tempo.finish.at(backswing);
    return -finish * through * (2.0f - through);
}

float swing_meter_rise(const float elapsed, const swing_tuning& tuning) {
    return std::max(0.0f, elapsed / tuning.meter_full_seconds);
}

float swing_meter_at(const float elapsed, const float cap, const swing_tuning& tuning) {
    return std::min(swing_meter_rise(elapsed, tuning), cap);
}

float strike_timing_at(const float elapsed, const float cap, const swing_tuning& tuning) {
    const float off = elapsed - cap * tuning.meter_full_seconds;
    const float beyond = std::max(0.0f, std::abs(off) - tuning.timing_window_seconds);
    const float share = std::min(1.0f, beyond / tuning.timing_full_seconds);
    return off < 0.0f ? -share : share;
}
