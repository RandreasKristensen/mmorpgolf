#include "fault_check.h"

#include "check_support.h"
#include "renderer/framebuffer.h"
#include "renderer/gl_loader.h"
#include "renderer/gl_timer.h"
#include "renderer/picture_size.h"
#include "renderer/scene_fault_pass.h"
#include "renderer/shader.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <glm/vec3.hpp>

namespace {
constexpr int shipped_lines = 360;
constexpr int timed_frames = 120;
const glm::vec3 highlight(60000.0f, 30000.0f, 1.0f);  // near R11G11B10F's largest, and finite

struct injection {
    const char* name;
    glm::vec3 value;
    bool from_nothing;  // normalize(0) in the shader instead of `value`
    bool must_keep;     // the scene's format must keep it for the check to find
};

// A full-screen quad as crt.vert reads it: position.xyz, uv.
class screen_quad {
public:
    screen_quad() {
        const float quad[] = {-1, -1, 0, 0, 0, 1, -1, 0, 1, 0, 1, 1, 0, 1, 1, -1, -1, 0, 0, 0, 1, 1, 0, 1, 1, -1, 1, 0, 0, 1};
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
        glBindVertexArray(0);
    }
    ~screen_quad() {
        glDeleteBuffers(1, &vbo_);
        glDeleteVertexArrays(1, &vao_);
    }
    screen_quad(const screen_quad&) = delete;
    screen_quad& operator=(const screen_quad&) = delete;
    unsigned int vao() const { return vao_; }
    // Through `shader`, into whatever is bound.
    void draw(const shader_program& shader) const {
        shader.use();
        glBindVertexArray(vao_);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
    }

private:
    unsigned int vao_ = 0;
    unsigned int vbo_ = 0;
};

// A scene in the scene's format, drawn by fault_inject.frag, and the check on it.
class fault_rig {
public:
    bool init(const std::string& asset_root, const int width, const int height) {
        width_ = width;
        height_ = height;
        return inject_.load_from_files(check_shader_path(asset_root, "crt.vert"),
                                       asset_root + "/../tooling/picture_check/fault_inject.frag") &&
            pass_.init(check_shader_path(asset_root, ""), quad_.vao()) &&
            scene_.init(width, height, framebuffer_format{framebuffer_color::hdr, framebuffer_depth::none, false, false});
    }

    void shutdown() {
        pass_.shutdown();
        inject_.shutdown();
        scene_.shutdown();
    }

    // The scene drawn as `highlight` with `fault` at `at`, if any.
    void draw(const std::optional<injection>& fault, const glm::ivec2 at) {
        scene_.bind();
        glViewport(0, 0, width_, height_);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        inject_.use();
        inject_.set_vec3("u_base", highlight);
        inject_.set_vec3("u_value", fault ? fault->value : highlight);
        inject_.set_int("u_kind", fault && fault->from_nothing ? 1 : 0);
        inject_.set_float("u_zero", 0.0f);
        inject_.set_vec2("u_at", glm::vec2(fault ? at : glm::ivec2(-1)));
        quad_.draw(inject_);
    }

    std::optional<std::uint64_t> submit() { return pass_.submit(scene_.color_texture(), width_, height_, timers_); }
    std::vector<scene_fault_reading> collect() { return pass_.collect(); }
    // Every check in flight read.
    std::vector<scene_fault_reading> finish() {
        glFinish();
        return pass_.collect();
    }
    const framebuffer& scene() const { return scene_; }
    int width() const { return width_; }
    int height() const { return height_; }

private:
    screen_quad quad_;
    int width_ = 0;
    int height_ = 0;
    shader_program inject_;
    scene_fault_pass pass_;
    framebuffer scene_;
    gl_timer_pool timers_;  // never started: the check's stage goes untimed here
};

// What a readback of the stored scene finds not finite: the count and the first.
scene_fault_reading read_back(const fault_rig& rig) {
    const std::vector<glm::vec4> pixels = read_colors(rig.scene(), rig.width(), rig.height());
    framebuffer::bind_default();
    scene_fault_reading found;
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        const glm::vec4& p = pixels[i];
        if (std::isfinite(p.r) && std::isfinite(p.g) && std::isfinite(p.b)) { continue; }
        if (found.non_finite++ == 0) {
            found.pixel = glm::ivec2(static_cast<int>(i % static_cast<std::size_t>(rig.width())),
                                     static_cast<int>(i / static_cast<std::size_t>(rig.width())));
        }
    }
    return found;
}

// A clean scene and each injection into one pixel, checked against the stored target's readback.
int check_injections(fault_rig& rig) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    const std::vector<std::optional<injection>> cases{std::nullopt,
                                                      injection{"NaN", glm::vec3(nan, 0.5f, 0.5f), false, true},
                                                      injection{"+infinity", glm::vec3(0.5f, infinity, 0.5f), false, true},
                                                      injection{"-infinity", glm::vec3(0.5f, 0.5f, -infinity), false, false},
                                                      injection{"normalize(0)", glm::vec3(0.0f), true, true},
                                                      injection{"1e30", glm::vec3(1.0e30f), false, false}};
    const glm::ivec2 at(rig.width() / 3, rig.height() / 4);
    int failures = 0;
    for (const std::optional<injection>& fault : cases) {
        rig.draw(fault, at);
        const std::optional<std::uint64_t> frame = rig.submit();
        const std::vector<scene_fault_reading> readings = rig.finish();
        const scene_fault_reading stored = read_back(rig);
        const bool read = frame && readings.size() == 1 && readings[0].frame == *frame;
        const scene_fault_reading counted = read ? readings[0] : scene_fault_reading{};
        const bool agrees = read && counted.non_finite == stored.non_finite && (stored.non_finite == 0 || counted.pixel == stored.pixel);
        const bool kept = fault ? !fault->must_keep || (stored.non_finite == 1 && stored.pixel == at) : stored.non_finite == 0;
        std::printf("    %-13s stored %d not finite, counted %d at (%d, %d): %s\n", fault ? fault->name : "clean",
                    stored.non_finite, counted.non_finite, counted.pixel.x, counted.pixel.y,
                    agrees && kept ? "ok" : !kept ? "FAILED (the format lost it)" : "FAILED");
        failures += agrees && kept ? 0 : 1;
    }
    return failures;
}

// Frames drawn and checked back to back, read whenever ready: each reading is its own frame's.
int check_sequence(fault_rig& rig) {
    const injection nan{"NaN", glm::vec3(std::numeric_limits<float>::quiet_NaN()), false, true};
    // Clean, a one-frame fault, clean, three repeated faults in different places, clean.
    const std::vector<std::optional<glm::ivec2>> frames{std::nullopt, glm::ivec2(5, 7), std::nullopt, glm::ivec2(100, 20),
                                                        glm::ivec2(200, 40), glm::ivec2(300, 60), std::nullopt};
    std::vector<std::pair<std::uint64_t, std::optional<glm::ivec2>>> drawn;
    std::vector<scene_fault_reading> readings;
    const auto keep = [&readings](const std::vector<scene_fault_reading>& more) { readings.insert(readings.end(), more.begin(), more.end()); };
    for (const std::optional<glm::ivec2>& fault : frames) {
        rig.draw(fault ? std::optional<injection>(nan) : std::nullopt, fault.value_or(glm::ivec2(-1)));
        std::optional<std::uint64_t> frame = rig.submit();
        if (!frame) {
            // Every readback in flight: the game leaves this frame unchecked; here wait and check it.
            keep(rig.finish());
            frame = rig.submit();
        }
        if (!frame) { return 1; }
        drawn.emplace_back(*frame, fault);
        keep(rig.collect());
    }
    keep(rig.finish());
    int failures = readings.size() == drawn.size() ? 0 : 1;
    for (const auto& [frame, fault] : drawn) {
        const auto reading = std::find_if(readings.begin(), readings.end(), [&](const scene_fault_reading& r) { return r.frame == frame; });
        const bool ok = reading != readings.end() && reading->non_finite == (fault ? 1 : 0) && (!fault || reading->pixel == *fault);
        failures += ok ? 0 : 1;
        if (!ok) { std::printf("    sequence: frame %llu read wrong\n", static_cast<unsigned long long>(frame)); }
    }
    std::printf("    sequence: %zu frames, %zu readings: %s\n", drawn.size(), readings.size(), failures == 0 ? "ok" : "FAILED");
    return failures;
}

// The check's GPU time a frame (a timer query round it) and its CPU time
// (submitting and collecting, never waiting), at a picture's size.
void measure(fault_rig& rig, const char* label) {
    unsigned int query = 0;
    glGenQueries(1, &query);
    double gpu_ms = 0.0;
    double cpu_ms = 0.0;
    rig.draw(std::nullopt, glm::ivec2(-1));
    for (int i = 0; i < timed_frames; ++i) {
        glBeginQuery(GL_TIME_ELAPSED, query);
        const auto start = std::chrono::steady_clock::now();
        rig.submit();
        rig.collect();
        cpu_ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 nanoseconds = 0;
        glGetQueryObjectui64v(query, GL_QUERY_RESULT, &nanoseconds);
        gpu_ms += static_cast<double>(nanoseconds) / 1.0e6;
    }
    rig.finish();
    glDeleteQueries(1, &query);
    std::printf("    cost %s (%d x %d): GPU %.1f us, CPU %.1f us a frame\n", label, rig.width(), rig.height(),
                gpu_ms * 1000.0 / timed_frames, cpu_ms * 1000.0 / timed_frames);
}

// guard_probe.frag's cases, every result finite and of unit length.
int check_guards(const std::string& asset_root, const std::filesystem::path& out) {
    // The probe reads its includes beside it, as every shader does.
    const std::filesystem::path probe = out / "guard_probe";
    std::error_code made;
    std::filesystem::create_directories(probe, made);
    const std::filesystem::path shaders = std::filesystem::path(asset_root) / "picture" / "shaders";
    const std::filesystem::path tooling = std::filesystem::path(asset_root) / ".." / "tooling" / "picture_check";
    bool copied = true;
    for (const auto& [from, name] : {std::pair{shaders, "guarded.glsl"}, {shaders, "tree_view.glsl"}, {tooling, "guard_probe.frag"}}) {
        std::error_code failed;
        std::filesystem::copy_file(from / name, probe / name, std::filesystem::copy_options::overwrite_existing, failed);
        copied = copied && !failed;
    }
    constexpr int width = 729;  // (8 + 1)^3 stored normals at the most coverage probed
    constexpr int height = 10;
    const screen_quad quad;
    shader_program shader;
    framebuffer target;
    if (!copied || !shader.load_from_files(check_shader_path(asset_root, "crt.vert"), (probe / "guard_probe.frag").string()) ||
        !target.init(width, height, framebuffer_format{framebuffer_color::exact, framebuffer_depth::none, false, false})) {
        std::printf("    guards: cannot set up\n");
        return 1;
    }
    target.bind();
    glViewport(0, 0, width, height);
    quad.draw(shader);
    const std::vector<glm::vec4> results = read_colors(target, width, height);
    framebuffer::bind_default();
    int wrong = 0;
    for (std::size_t i = 0; i < results.size(); ++i) {
        const glm::vec4& r = results[i];
        const bool ok = std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.z) && std::abs(r.w - 1.0f) < 1.0e-3f;
        if (!ok && wrong++ < 8) {
            std::printf("    guards: case (%zu, %zu) gives %g %g %g\n", i % width, i / width, static_cast<double>(r.x),
                        static_cast<double>(r.y), static_cast<double>(r.z));
        }
    }
    std::printf("    guards: %zu cases, %d wrong: %s\n", results.size(), wrong, wrong == 0 ? "ok" : "FAILED");
    shader.shutdown();
    target.shutdown();
    return wrong == 0 ? 0 : 1;
}
}

fault_check_result check_scene_faults(const std::string& asset_root, const std::filesystem::path& out) {
    fault_check_result result;
    std::printf("  faults\n");
    // The shipped picture's scene at 16:9 and 21:9.
    for (const auto& [label, window_width] : {std::pair{"16:9", 1920}, {"21:9", 2560}}) {
        const picture_size picture = picture_size_for_window(window_width, 1080, shipped_lines, shipped_lines);
        fault_rig sized;
        if (!sized.init(asset_root, picture.width, picture.height)) {
            std::printf("  faults: cannot set up\n");
            sized.shutdown();
            return result;
        }
        result.ran = true;
        result.failures += check_injections(sized);
        result.failures += check_sequence(sized);
        measure(sized, label);
        sized.shutdown();
    }
    result.failures += check_guards(asset_root, out);
    std::printf("  faults: %s\n", result.failures == 0 ? "ok" : "FAILED");
    return result;
}
