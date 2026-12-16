#include "pixel_ball_check.h"
#include "check_support.h"
#include "renderer/gl_loader.h"
#include "renderer/lighting_uniforms.h"
#include "renderer/pixel_floor.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/tape_pass.h"
#include "renderer/world_marker_renderer.h"
#include <algorithm>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>

bool check_pixel_ball(const std::string& root) {
    SDL_SetLogOutputFunction([](void*, int, SDL_LogPriority, const char* message) { std::fprintf(stderr, "%s\n", message); }, nullptr);
    constexpr int side = 64;
    framebuffer target;
    lighting_uniforms light;
    world_marker_renderer markers;
    if (!target.init(side, side)) { std::printf("target init failed\n"); return false; }
    if (!light.init()) { std::printf("lighting init failed\n"); return false; }
    if (!markers.init(check_shader_path(root, "world_marker.vert"), check_shader_path(root, "lit_flat.frag"), true)) {
        std::printf("marker init failed\n"); return false;
    }
    render_lighting lighting;
    lighting.ambient_sky = lighting.ambient_ground = glm::vec3(1.0f);
    scene_haze haze;
    haze.full_distance = 1000000.0f;
    light.upload(lighting, haze, {}, nullptr);
    int failures = 0;
    const auto projection = glm::perspective(glm::radians(60.0f), 1.0f, 0.1f, 1000.0f);
    const float footprint = 2.0f / (projection[1][1] * side);
    // Walk in depth and across subpixel phases: at most one sample, with gaps allowed.
    for (int distance = 5; distance <= 300; distance += 5) {
        for (int phase = 0; phase < 16; ++phase) {
            const float shift = static_cast<float>(phase) / 16.0f;
            render_remote_ball ball;
            ball.position = {shift * distance * footprint, shift * distance * footprint, -static_cast<float>(distance)};
            world_marker_batch batch;
            for (std::size_t part = 0; part < static_cast<std::size_t>(marker_part::balls); ++part) {
                batch.end_part(static_cast<marker_part>(part));
            }
            figure_colors colors;
            colors.ball = glm::vec3(1.0f); colors.ball_shirt_share = 0.0f;
            colors.shirts = {glm::vec3(1.0f)};
            append_remote_ball(batch, ball, 0.05f, colors, 1.0f);
            batch.end_part(marker_part::balls);
            markers.stage(batch, nullptr);
            target.bind(); glViewport(0, 0, side, side);
            glEnable(GL_DEPTH_TEST); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            markers.draw(batch, marker_view::scene, projection, {}, nullptr, glm::vec4(0, 0, 0, footprint));
            const auto pixels = read_colors(target, side, side);
            const auto covered = std::count_if(pixels.begin(), pixels.end(), [](const glm::vec4& pixel) { return pixel.r > 0.5f; });
            failures += covered <= 1 ? 0 : 1;
        }
    }
    // A fullscreen quad for the actual tape pass.
    constexpr float quad[] = {-1,-1,0,0,0, 1,-1,0,1,0, 1,1,0,1,1, -1,-1,0,0,0, 1,1,0,1,1, -1,1,0,0,1};
    GLuint vao = 0, buffer = 0;
    glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    glGenBuffers(1, &buffer); glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    tape_style style;
    style.twitter = 0.3f; style.fields_per_second = 60;
    style.fresh.luma_lines = style.fresh.chroma_lines = 100000;
    style.fresh.highlight_knee = style.fresh.saturation = 1;
    style.chroma_noise_size = style.wobble_span = style.tracking_height = 1;
    tape_pass tape;
    bool passed = tape.init(check_shader_path(root, "crt.vert"), check_shader_path(root, "tape.frag"), vao, style) && tape.ensure_size(side, side);
    if (passed) {
        // Flat, step, two-line bar, bright and dark single lines, and a one-pixel ball.
        for (int pattern = 0; pattern < 6; ++pattern) {
            std::vector<glm::vec4> input(side * side, glm::vec4(pattern == 4 ? 1.0f : 0.0f));
            for (int y = 0; y < side; ++y) {
                for (int x = 0; x < side; ++x) {
                    const bool marked = pattern == 0 || (pattern == 1 && y >= 32) ||
                        (pattern == 2 && (y == 32 || y == 33)) || ((pattern == 3 || pattern == 4) && y == 32) ||
                        (pattern == 5 && x == 32 && y == 32);
                    if (marked) { input[y * side + x] = glm::vec4(pattern == 4 ? 0.0f : 1.0f); }
                }
            }
            glBindTexture(GL_TEXTURE_2D, target.color_texture());
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, side, side, GL_RGBA, GL_FLOAT, input.data());
            for (int parity = 0; parity < 2; ++parity) {
                tape.draw(target.color_texture(), static_cast<float>(pattern * 2 + parity) / 60.0f, 0);
                std::vector<glm::vec4> output(side * side);
                glReadPixels(0, 0, side, side, GL_RGBA, GL_FLOAT, output.data());
                for (std::size_t i = 0; i < input.size(); ++i) {
                    const float error = std::abs(output[i].r - input[i].r);
                    if (error > (pattern < 3 ? 0.01f : 0.31f)) { ++failures; }
                }
                if (pattern == 3 || pattern == 5) {
                    const float expected = parity == 0 ? 0.7f : 1.0f;
                    if (std::abs(output[32 * side + 32].r - expected) > 0.01f) { ++failures; }
                }
            }
        }
    }
    tape.shutdown(); glDeleteBuffers(1, &buffer); glDeleteVertexArrays(1, &vao);
    markers.shutdown(); light.shutdown(); target.shutdown();
    std::printf("pixel ball and tape: %d failures: %s\n", failures, passed && failures == 0 ? "all passed" : "FAILED");
    return passed && failures == 0;
}

