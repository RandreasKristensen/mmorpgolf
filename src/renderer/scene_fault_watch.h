#pragma once

// What becomes of the scene fault check's readings (renderer/scene_fault_pass.h)
// in play. A reading arrives a few frames after the frame it checked, so each
// checked frame's view is kept until then: a fault is reported with the view
// that drew it, never a later one. Reports come at most once per interval;
// the faults between them are counted into the next. GL-free.

#include "renderer/scene_capture.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <glm/vec2.hpp>

struct scene_fault_reading {
    std::uint64_t frame = 0;  // the check's serial (scene_fault_pass::submit)
    int non_finite = 0;
    glm::ivec2 pixel{-1};     // one of them, from the bottom left; -1 with none
};

struct scene_fault_report {
    scene_fault_reading reading;
    std::optional<scene_capture> view;  // the checked frame's, unless forgotten
    long long frames_since_report = 0;  // faulty frames this report covers, its own included
    long long pixels_since_report = 0;
    long long faulty_frames = 0;        // since the watch began
};

class scene_fault_watch {
public:
    // A reading this many checks late has lost its view.
    static constexpr std::size_t kept_views = 16;

    explicit scene_fault_watch(const double report_interval_seconds)
        : report_interval_seconds_(report_interval_seconds) {}

    // The view drawn in the checked frame `frame`.
    void checked(std::uint64_t frame, const scene_capture& view);
    // A report, or nullopt for a clean frame or one within the interval of
    // the last report (counted into the next). `now_seconds` is any steady clock.
    std::optional<scene_fault_report> read(const scene_fault_reading& reading, double now_seconds);
    // Faulty frames read but not yet reported.
    long long unreported_frames() const { return frames_since_report_; }

private:
    struct kept_view {
        std::uint64_t frame = 0;
        scene_capture view;
    };
    double report_interval_seconds_;
    std::array<kept_view, kept_views> views_{};
    std::optional<double> last_report_seconds_;
    long long frames_since_report_ = 0;
    long long pixels_since_report_ = 0;
    long long faulty_frames_ = 0;
};

// The report as one log line: what, where and in which light, for a person to
// find it again.
std::string scene_fault_log_line(const scene_fault_report& report);

// The report's view as a capture (scene_capture_json) with the check's reading.
json scene_fault_capture_json(const scene_fault_report& report);
