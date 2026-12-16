#pragma once

// Counts the pixels of the scene the camcorder records that are not finite
// (NaN or infinity), every frame the scene is drawn, in play and in god mode
// alike (assets/picture/shaders/scene_fault*): each pixel of a smaller target
// counts a block of the scene's, smaller targets sum blocks of those down to
// one block, and one vertex sums that into a buffer by transform feedback.
// The buffers are a ring, each mapped frames later once its fence has passed,
// so the render thread never waits on the GPU (glReadPixels into a buffer, on
// one driver, waited for the whole frame). It reads the very texture the
// camcorder records, as stored: R11G11B10F keeps NaN and +infinity and stores
// anything negative, -infinity too, as 0, and anything past its largest as
// that, which the camcorder never spreads.

#include "renderer/framebuffer.h"
#include "renderer/gl_storage.h"
#include "renderer/gl_timer.h"
#include "renderer/scene_fault_watch.h"
#include "renderer/shader.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class scene_fault_pass {
public:
    explicit scene_fault_pass(gl_storage storage = {})
        : storage_(storage), count_(storage), sum_(storage), readout_(storage) {}

    // `shader_dir` holds scene_fault* and crt.vert; `screen_vao` is the
    // caller's full-screen quad.
    bool init(const std::string& shader_dir, unsigned int screen_vao);
    void shutdown();
    // Checks `scene` (`width` x `height`) and returns the check's serial, or
    // nullopt when every readback is still in flight and this frame goes unchecked.
    std::optional<std::uint64_t> submit(unsigned int scene, int width, int height, gl_timer_pool& timers);
    // The readings the GPU has finished, oldest first, without waiting.
    std::vector<scene_fault_reading> collect();

private:
    // Enough for the GPU to run a few frames behind before a check is skipped.
    static constexpr std::size_t readbacks = 4;
    struct readback {
        unsigned int buffer = 0;
        void* fence = nullptr;  // a GLsync while in flight
        std::uint64_t frame = 0;
    };

    // The levels for a scene of `width` x `height`, down to one block.
    bool ensure_levels(int width, int height);

    gl_storage storage_;
    shader_program count_;
    shader_program sum_;
    shader_program readout_;
    std::vector<framebuffer> levels_;
    int scene_width_ = 0;
    int scene_height_ = 0;
    std::array<readback, readbacks> readbacks_{};
    std::uint64_t next_frame_ = 1;
    unsigned int screen_vao_ = 0;
};
