#include "doctest.h"

#include "renderer/scene_fault_watch.h"

#include <iostream>
#include <optional>
#include <string>

namespace {
constexpr double interval = 10.0;

scene_capture view_at(const float x) {
    scene_capture view;
    view.course = "fixture";
    view.eye = glm::vec3(x, 1.7f, 0.0f);
    view.fov_degrees = 60.0f;
    view.scene_lines = 360;
    view.window_width = 1920;
    view.window_height = 1080;
    return view;
}

scene_fault_reading faulty(const std::uint64_t frame, const int pixels = 1) {
    return scene_fault_reading{frame, pixels, glm::ivec2(12, 34)};
}
}

TEST_CASE("a clean scene is never reported") {
    scene_fault_watch watch(interval);
    for (std::uint64_t frame = 1; frame <= 40; ++frame) {
        watch.checked(frame, view_at(static_cast<float>(frame)));
        CHECK(!watch.read(scene_fault_reading{frame, 0, glm::ivec2(-1)}, static_cast<double>(frame)).has_value());
    }
    CHECK(watch.unreported_frames() == 0);
}

TEST_CASE("a one-frame fault is reported with the view of the frame that drew it, not a later one") {
    scene_fault_watch watch(interval);
    // The reading for frame 3 arrives after frames 4 and 5 were drawn.
    for (std::uint64_t frame = 1; frame <= 5; ++frame) { watch.checked(frame, view_at(static_cast<float>(frame))); }
    const std::optional<scene_fault_report> report = watch.read(faulty(3, 2), 0.0);
    REQUIRE(report.has_value());
    REQUIRE(report->view.has_value());
    CHECK(report->view->eye.x == 3.0f);
    CHECK(report->reading.non_finite == 2);
    CHECK(report->frames_since_report == 1);
    CHECK(report->faulty_frames == 1);
    // The next frame is clean.
    CHECK(!watch.read(scene_fault_reading{4, 0, glm::ivec2(-1)}, 0.1).has_value());
    CHECK(watch.unreported_frames() == 0);
}

TEST_CASE("repeated faults are reported once an interval, with every occurrence counted") {
    scene_fault_watch watch(interval);
    for (std::uint64_t frame = 1; frame <= 30; ++frame) {
        watch.checked(frame, view_at(static_cast<float>(frame)));
        const std::optional<scene_fault_report> report = watch.read(faulty(frame, 3), static_cast<double>(frame) * 0.5);
        // Reports at 0.5 s (frame 1) and 10.5 s (frame 21).
        CHECK(report.has_value() == (frame == 1 || frame == 21));
        if (report && frame == 21) {
            CHECK(report->frames_since_report == 20);
            CHECK(report->pixels_since_report == 60);
            CHECK(report->faulty_frames == 21);
            REQUIRE(report->view.has_value());
            CHECK(report->view->eye.x == 21.0f);
        }
    }
    CHECK(watch.unreported_frames() == 9);
}

TEST_CASE("a reading whose view is forgotten is reported without one") {
    scene_fault_watch watch(interval);
    for (std::uint64_t frame = 1; frame <= scene_fault_watch::kept_views + 5; ++frame) {
        watch.checked(frame, view_at(static_cast<float>(frame)));
    }
    const std::optional<scene_fault_report> report = watch.read(faulty(2), 0.0);
    REQUIRE(report.has_value());
    CHECK(!report->view.has_value());
    CHECK(scene_fault_log_line(*report).find("no longer kept") != std::string::npos);
}

TEST_CASE("a fault's log line and capture say where, when and in which light") {
    scene_fault_watch watch(interval);
    scene_capture view = view_at(5.0f);
    view.hour = 13.5f;
    view.weather.cloud = 1.0f;
    view.clock_seconds = 42.25f;
    watch.checked(9, view);
    const std::optional<scene_fault_report> report = watch.read(faulty(9, 4), 0.0);
    REQUIRE(report.has_value());
    const std::string line = scene_fault_log_line(*report);
    for (const char* part : {"frame 9", "4 pixels not finite", "(12, 34)", "Course fixture", "renderer clock 42.25 s",
                             "hour 13.50", "cloud 1.00"}) {
        if (line.find(part) == std::string::npos) { std::cerr << "missing from the log line: " << part << "\n"; }
        CHECK(line.find(part) != std::string::npos);
    }
    const json record = scene_fault_capture_json(*report);
    // It replays as any capture does.
    REQUIRE(read_scene_capture(record).value.has_value());
    CHECK(read_scene_capture(record).value->eye.x == 5.0f);
    CHECK(record["fault_check"]["non_finite"] == 4);
    CHECK(record["fault_check"]["frame"] == 9);
}
