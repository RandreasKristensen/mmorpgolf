#include "game/radio_share.h"

#include <algorithm>
#include <cmath>

bool valid_track(const std::string& track) {
    return track.empty() || (track.size() == 64 && std::all_of(track.begin(), track.end(), [](const char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    }));
}

std::int64_t radio_position_at(const radio_session& session, const std::int64_t now_ms) {
    const std::int64_t played = session.playing ? std::max<std::int64_t>(0, now_ms - session.anchored_at_ms) : 0;
    return std::max<std::int64_t>(0, session.position_ms + played);
}

std::string check_radio_change(const std::optional<radio_session>& row, const std::uint64_t caller, const bool seated,
                               const std::uint64_t base_revision, const std::string& track, const std::int64_t position_ms,
                               const std::int64_t at_ms, const std::int64_t now_ms, const server_tuning& tuning) {
    const auto max_position = static_cast<std::int64_t>(tuning.radio_max_track_hours * 3600.0f * 1000.0f);
    const auto slack = static_cast<std::int64_t>(tuning.radio_time_slack_seconds * 1000.0f);
    if (!valid_track(track) || position_ms < 0 || position_ms > max_position || std::abs(at_ms - now_ms) > slack) {
        return error_invalid_radio;
    }
    if (row && row->controller == caller) { return {}; }
    if (!seated) { return error_radio_not_seated; }
    if (base_revision != (row ? row->revision : 0)) { return error_radio_changed; }
    return {};
}

std::int64_t radio_anchor(const std::int64_t at_ms, const std::int64_t now_ms) {
    return std::min(at_ms, now_ms);
}

bool radio_send_due(const std::optional<radio_session>& sent, const radio_session& now, const float since_sent,
                    const net_tuning& tuning) {
    if (!sent || sent->track != now.track || sent->playing != now.playing) { return true; }
    if (!now.playing) { return false; }
    if (since_sent < tuning.radio_min_update_seconds) { return false; }
    if (since_sent >= tuning.radio_update_seconds) { return true; }
    const std::int64_t drift = radio_position_at(*sent, now.anchored_at_ms) - now.position_ms;
    return static_cast<float>(std::abs(drift)) / 1000.0f > tuning.radio_drift_seconds;
}

std::optional<float> radio_correction(const float measured, const float wanted, const float since_correction,
                                      const net_tuning& tuning) {
    if (std::abs(measured - wanted) <= tuning.radio_drift_seconds || since_correction < tuning.radio_correction_seconds) {
        return std::nullopt;
    }
    return std::max(0.0f, wanted);
}
