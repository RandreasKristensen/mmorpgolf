#include "renderer/scene_fault_pass.h"

#include "renderer/gl_loader.h"

#include <algorithm>
#include <filesystem>

namespace {
// Pixels each way one pixel of the next level counts or sums: wide enough to
// take few levels, narrow enough that each level is many parallel pixels.
constexpr int block = 8;
constexpr GLsizei screen_quad_vertices = 6;
constexpr std::size_t reading_bytes = 4 * sizeof(float);
const framebuffer_format level_format{framebuffer_color::exact, framebuffer_depth::none, false, false};

std::string shader_file(const std::string& dir, const char* name) {
    return (std::filesystem::path(dir) / name).string();
}

GLsync as_sync(void* fence) { return static_cast<GLsync>(fence); }

int blocks_over(const int pixels) { return std::max(1, (pixels + block - 1) / block); }
}

bool scene_fault_pass::init(const std::string& shader_dir, const unsigned int screen_vao) {
    screen_vao_ = screen_vao;
    const std::string vertex = shader_file(shader_dir, "crt.vert");
    if (!count_.load_from_files(vertex, shader_file(shader_dir, "scene_fault.frag")) ||
        !sum_.load_from_files(vertex, shader_file(shader_dir, "scene_fault_sum.frag")) ||
        !readout_.load_captured(shader_file(shader_dir, "scene_fault_readout.vert"), {"v_reading"})) {
        return false;
    }
    count_.use();
    count_.set_int("u_block", block);
    count_.set_int("u_scene", 0);
    sum_.use();
    sum_.set_int("u_block", block);
    sum_.set_int("u_below", 0);
    readout_.use();
    readout_.set_int("u_below", 0);
    for (readback& slot : readbacks_) {
        glGenBuffers(1, &slot.buffer);
        glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, slot.buffer);
        storage_.buffer(slot.buffer, GL_TRANSFORM_FEEDBACK_BUFFER, reading_bytes, nullptr, GL_STREAM_READ);
    }
    glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
    return true;
}

void scene_fault_pass::shutdown() {
    for (readback& slot : readbacks_) {
        if (slot.fence != nullptr) { glDeleteSync(as_sync(slot.fence)); }
        storage_.delete_buffer(slot.buffer);
        slot = readback{};
    }
    count_.shutdown();
    sum_.shutdown();
    readout_.shutdown();
    for (framebuffer& level : levels_) { level.shutdown(); }
    levels_.clear();
    scene_width_ = 0;
    scene_height_ = 0;
}

bool scene_fault_pass::ensure_levels(const int width, const int height) {
    if (width == scene_width_ && height == scene_height_ && !levels_.empty()) { return true; }
    for (framebuffer& level : levels_) { level.shutdown(); }
    levels_.clear();
    scene_width_ = width;
    scene_height_ = height;
    int columns = blocks_over(width);
    int rows = blocks_over(height);
    while (true) {
        levels_.emplace_back(storage_);
        if (!levels_.back().init(columns, rows, level_format)) {
            levels_.clear();
            return false;
        }
        if (columns <= block && rows <= block) { return true; }
        columns = blocks_over(columns);
        rows = blocks_over(rows);
    }
}

std::optional<std::uint64_t> scene_fault_pass::submit(const unsigned int scene, const int width, const int height,
                                                      gl_timer_pool& timers) {
    const auto free = std::find_if(readbacks_.begin(), readbacks_.end(), [](const readback& slot) { return slot.fence == nullptr; });
    if (free == readbacks_.end() || free->buffer == 0 || !ensure_levels(width, height)) { return std::nullopt; }
    timers.begin(gpu_profile_stage::faults);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(screen_vao_);
    glActiveTexture(GL_TEXTURE0);
    unsigned int below = scene;
    for (std::size_t i = 0; i < levels_.size(); ++i) {
        const shader_program& shader = i == 0 ? count_ : sum_;
        levels_[i].bind();
        glViewport(0, 0, levels_[i].width(), levels_[i].height());
        shader.use();
        glBindTexture(GL_TEXTURE_2D, below);
        glDrawArrays(GL_TRIANGLES, 0, screen_quad_vertices);
        record_draw_call(shader.profile());
        below = levels_[i].color_texture();
    }
    // The last level's sum, written by the GPU into the buffer this check maps.
    readout_.use();
    glBindTexture(GL_TEXTURE_2D, below);
    glEnable(GL_RASTERIZER_DISCARD);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, free->buffer);
    glBeginTransformFeedback(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, 1);
    glEndTransformFeedback();
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
    glDisable(GL_RASTERIZER_DISCARD);
    record_draw_call(readout_.profile());
    glBindVertexArray(0);
    free->fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    free->frame = next_frame_++;
    timers.end();
    return free->frame;
}

std::vector<scene_fault_reading> scene_fault_pass::collect() {
    std::vector<scene_fault_reading> readings;
    for (readback& slot : readbacks_) {
        if (slot.fence == nullptr) { continue; }
        const GLenum state = glClientWaitSync(as_sync(slot.fence), 0, 0);
        if (state != GL_ALREADY_SIGNALED && state != GL_CONDITION_SATISFIED) { continue; }
        glDeleteSync(as_sync(slot.fence));
        slot.fence = nullptr;
        float values[4] = {};
        glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, slot.buffer);
        if (const void* mapped = glMapBufferRange(GL_TRANSFORM_FEEDBACK_BUFFER, 0, reading_bytes, GL_MAP_READ_BIT)) {
            std::copy_n(static_cast<const float*>(mapped), 4, values);
            glUnmapBuffer(GL_TRANSFORM_FEEDBACK_BUFFER);
        }
        glBindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, 0);
        scene_fault_reading reading;
        reading.frame = slot.frame;
        reading.non_finite = static_cast<int>(values[0]);
        reading.pixel = values[1] > 0.0f ? glm::ivec2(static_cast<int>(values[1]) - 1, static_cast<int>(values[2]) - 1) : glm::ivec2(-1);
        readings.push_back(reading);
    }
    std::sort(readings.begin(), readings.end(),
              [](const scene_fault_reading& a, const scene_fault_reading& b) { return a.frame < b.frame; });
    return readings;
}
