#include "renderer/scene_fault_watch.h"

#include <algorithm>
#include <cstdio>

namespace {
// What snprintf wrote into `buffer`, cut where it ran out of room.
template <std::size_t size>
std::string printed(const char (&buffer)[size], const int written) {
    return std::string(buffer, std::min(static_cast<std::size_t>(std::max(written, 0)), size - 1));
}
}

void scene_fault_watch::checked(const std::uint64_t frame, const scene_capture& view) {
    views_[frame % kept_views] = kept_view{frame, view};
}

std::optional<scene_fault_report> scene_fault_watch::read(const scene_fault_reading& reading, const double now_seconds) {
    if (reading.non_finite <= 0) { return std::nullopt; }
    ++faulty_frames_;
    ++frames_since_report_;
    pixels_since_report_ += reading.non_finite;
    if (last_report_seconds_ && now_seconds - *last_report_seconds_ < report_interval_seconds_) { return std::nullopt; }
    scene_fault_report report;
    report.reading = reading;
    const kept_view& kept = views_[reading.frame % kept_views];
    if (kept.frame == reading.frame) { report.view = kept.view; }
    report.frames_since_report = frames_since_report_;
    report.pixels_since_report = pixels_since_report_;
    report.faulty_frames = faulty_frames_;
    last_report_seconds_ = now_seconds;
    frames_since_report_ = 0;
    pixels_since_report_ = 0;
    return report;
}

std::string scene_fault_log_line(const scene_fault_report& report) {
    char line[512];
    std::string text = printed(line, std::snprintf(line, sizeof(line),
        "Scene fault: checked frame %llu has %d pixels not finite, one at (%d, %d); %lld faulty frames (%lld pixels) "
        "since the last report, %lld in all",
        static_cast<unsigned long long>(report.reading.frame), report.reading.non_finite, report.reading.pixel.x,
        report.reading.pixel.y, report.frames_since_report, report.pixels_since_report, report.faulty_frames));
    if (!report.view) { return text + "; its view is no longer kept"; }
    const scene_capture& view = *report.view;
    const auto number = [](const float value) { return static_cast<double>(value); };
    return text + printed(line, std::snprintf(line, sizeof(line),
        ". Course %s, eye (%.2f, %.2f, %.2f) looking at (%.2f, %.2f, %.2f), fov %.1f, zoom %.1f, renderer clock %.2f s, "
        "hour %.2f, day %lld, cloud %.2f, rain %.2f, fog %.2f, wind (%.1f, %.1f) m/s, %d lines in %d x %d",
        view.course.c_str(), number(view.eye.x), number(view.eye.y), number(view.eye.z), number(view.target.x),
        number(view.target.y), number(view.target.z), number(view.fov_degrees), number(view.magnification),
        number(view.clock_seconds), number(view.hour), static_cast<long long>(view.date), number(view.weather.cloud),
        number(view.weather.rain), number(view.weather.fog), number(view.wind.x), number(view.wind.z), view.scene_lines,
        view.window_width, view.window_height));
}

json scene_fault_capture_json(const scene_fault_report& report) {
    json record = report.view ? scene_capture_json(*report.view) : json::object();
    record["fault_check"] = json{{"frame", report.reading.frame},
                                 {"non_finite", report.reading.non_finite},
                                 {"pixel", json::array({report.reading.pixel.x, report.reading.pixel.y})}};
    return record;
}
