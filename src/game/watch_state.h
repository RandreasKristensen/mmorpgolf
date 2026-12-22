#pragma once

// The watch's presentation timeline, shared by local prediction and the server,
// and the compass's (held in the other hand, mine alone) on the same timeline.
// Coordinates are metres in the eye frame; times are seconds and UTC microseconds.
#include <algorithm>
#include <cstdint>

struct watch_tuning {
    float raise_seconds = 0.0f;
    float lower_seconds = 0.0f;
    float ahead_meters = 0.0f;
    float below_eye_meters = 0.0f;
    float side_meters = 0.0f;
    float from_wrist_meters = 0.0f;  // the case's middle up the forearm from the wrist
    float view_tilt_radians = 0.0f;
    float fist_curl_degrees = 0.0f;  // each finger joint's bend in the raised hand's fist
};

// Held up in the hand without the watch (renderer/compass_pose.h): in the
// eye frame before the view tilts down to it (so below_eye_meters reaches
// past the tilt), flat.
struct compass_tuning {
    float raise_seconds = 0.0f;
    float lower_seconds = 0.0f;
    float ahead_meters = 0.0f;
    float below_eye_meters = 0.0f;
    float side_meters = 0.0f;  // towards its hand's side
    float view_tilt_radians = 0.0f;
    float grip = 0.0f;  // the fingers' curl up round the case, 0 open to 1
};

struct watch_state {
    bool held = false;
    std::int64_t changed_at = 0;
    float from = 0.0f;
};

// `Timing`: watch_tuning or compass_tuning.
template <class Timing>
float watch_raise_at(const watch_state& state, const std::int64_t now, const Timing& tuning) {
    const float seconds = static_cast<float>(std::max<std::int64_t>(0, now - state.changed_at)) / 1000000.0f;
    const float duration = state.held ? tuning.raise_seconds : tuning.lower_seconds;
    const float travel = duration > 0.0f ? seconds / duration : 1.0f;
    return std::clamp(state.from + (state.held ? travel : -travel), 0.0f, 1.0f);
}

template <class Timing>
watch_state watch_changed(const watch_state& state, const bool held, const std::int64_t now, const Timing& tuning) {
    return state.held == held ? state : watch_state{held, now, watch_raise_at(state, now, tuning)};
}
