// Repeatable photographs of a prop through the game's loader, lit prop
// renderer, board text and complete recording pipeline: the four inspection
// views, its rear, a close look at its board and, on request, a close-up. The Python driver writes PNGs.
#include "core/window.h"
#include "core/screenshot.h"
#include "core/sky_frame.h"
#include "core/render_frame.h"
#include "core/vcr_frame.h"
#include "game/content_files.h"
#include "game/game_content.h"
#include "game/prop_loader.h"
#include "game/model_kinds.h"
#include "game/text_ids.h"
#include "renderer/hole_sign_batch.h"
#include "renderer/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <glm/geometric.hpp>
#include <string>
#include <vector>

namespace {
bool photograph_wrist(renderer& draw, window& display, game_state game, const text_assets& text,
    const prop_catalog& props, const lighting_palette& light, const skill_catalog& skills, const char* output) {
    const std::array<const char*, 6> names{"side", "front", "three_quarter", "tape_25m", "rear", "board"};
    bool ok = true;
    for (std::size_t view = 0; view < names.size(); ++view) {
        game.hand = view == 1 ? handedness::left : handedness::right;
        game.ride.reset();
        if (view == 4) { game.ride = cart_ride{}; }
        game.watch = watch_state{view != 3, 0, view == 3 ? 0.0f : 1.0f};
        game.player.position = glm::vec3(0); game.player.yaw = 0;
        sky_controls sky; sky.pinned_hour = view == 5 ? 2.5f : 14.5f;
        auto frame = make_render_data(game, text, skills, {}, props, 60, false);
        frame.watch_clock = place_clock_text(text, game, sky, 0);
        if (view == 2 && frame.my_figure && frame.my_figure->watch) {
            const glm::vec3 wrist(frame.my_figure->watch->frame[3]);
            frame.camera_position = wrist + glm::vec3(.30f,.10f,.30f);
            frame.camera_target = wrist;
            frame.remote_avatars.push_back(*frame.my_figure);
            frame.my_figure.reset();
        }
        frame.area_extent = 80; frame.area_center = {0,2,0};
        frame.lighting = make_render_lighting(game, light, sky, 0);
        frame.glow = light.colors.glow; frame.show_hud = false;
        for (int tick = 0; tick < 90; ++tick) {
            frame.clock_seconds = static_cast<float>(view * 400 + static_cast<std::size_t>(tick)) / 60;
            draw.render(frame, text);
        }
        ok = save_screenshot(display.sdl_window(), std::filesystem::path(output) / (std::string(names[view]) + ".bmp")) && ok;
    }
    return ok;
}
}

int main(const int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: mmorpgolf-preview-prop PROP.json OUTPUT_DIRECTORY [BOARD_LABEL]\n"); return 2;
    }
    const std::string root = MMORPGOLF_ASSETS_DIR;
    const auto source = read_text_file(argv[1]);
    const auto model = source ? parse_prop_from_text(*source) : std::nullopt;
    auto props = load_props(root);
    const auto content = load_game_content(root);
    const auto text = load_text_assets(root);
    const auto picture = load_picture_style(root);
    const auto light = load_lighting(root);
    if (!model || !props.props || !content.content || !text || !picture || !light) {
        std::fprintf(stderr, "cannot load prop or game content: %s %s\n", props.error.c_str(), content.error.c_str()); return 1;
    }
    const std::string id = std::filesystem::path(argv[1]).stem().string();
    (*props.props)[id] = *model;
    game_state game = make_game_state(*content.content, save_data{});
    game.place = content.content->hub;
    game.world.latitude_deg = 56; game.world.longitude_deg = 10;
    sky_controls sky; sky.pinned_hour = 14;
    window display;
    if (!display.init("mmorpgolf prop preview", 1280, 960, false, root + "/interface/icons/mmorpgolf-icon.bmp", true)) { return 1; }
    renderer draw;
    if (!draw.init(display.sdl_window(), root, *picture, *light, *props.props)) { display.shutdown(); return 1; }
    if (model->kind == "wristwatch" && std::getenv("MMORPGOLF_PREVIEW_WRIST")) {
        const bool ok = photograph_wrist(draw, display, game, *text, *props.props, *light, content.content->skills, argv[2]);
        draw.shutdown(); display.shutdown(); return ok ? 0 : 1;
    }
    play_area area;
    const bool watch = model->kind == "wristwatch";
    area.props = {{id, watch ? glm::vec3(0, .08f, 0) : glm::vec3(0)}};
    // The book shows its title; the bus the longest shipped destination.
    std::string label = argc == 4 ? argv[3] : model->kind == "hub_book" ? lookup_text(*text, text_hub_book_title) : "";
    for (const auto& course : content.content->courses) {
        if (argc != 4 && model->kind == "hub_bus" && course.name.size() > label.size()) { label = course.name; }
    }
    auto painted = prop_boards(area, *props.props, {label});
    if (watch) { for (auto& board_face : painted) { board_face.glow = light->colors.glow.display; } }
    const render_hole_signs boards = build_render_hole_signs(area, {}, painted, *text,
        light->colors, props.props->at(hole_sign_model), 1);
    const float front = model->kind == "hub_book" ? -1.0f : 1.0f;
    const glm::vec3 board = model->points.count("board_center") ? model->point("board_center") : glm::vec3(0, 1.5f, 0);
    // Built hub things are photographed from a distance that fits their size (4 m across: the usual 12 m).
    const bool fixture = model->kind == "hub_fixture" || model->kind == "hub_sign";
    const glm::vec3 extent = fixture ? model->point("body_max") - model->point("body_min") : glm::vec3(4);
    const float fit = fixture ? std::clamp(std::max({extent.x, extent.y, extent.z}) / 4.0f, 0.25f, 3.0f) : 1.0f;
    const float centre_height = fixture ? std::max(0.3f, model->point("body_max").y * 0.45f) : model->kind == "hub_book" ? 1.0f : 1.5f;
    std::vector<glm::vec3> eyes{{-12*fit,1.7f,0}, {0,1.7f,12*front*fit},
        {-8.485281f*fit,1.7f,8.485281f*front*fit}, {-17.67767f*fit,1.7f,17.67767f*front*fit}, {0,1.7f,-12*front*fit},
        {0, std::max(1.7f, board.y), board.z + 3*front}};
    std::vector<std::string> names{"side", "front", "three_quarter", "tape_25m", "rear", "board"};
    std::vector<glm::vec3> targets(eyes.size(), glm::vec3(0, centre_height, 0));
    targets[5] = board;
    if (watch) {
        const glm::vec3 centre(0, .08f, 0);
        eyes = {{.14f,.10f,0}, {0,.08f,.14f}, {-.10f,.12f,.10f}, {-.35f,.08f,.35f}, {0,.08f,-.14f}, {0,.08f,.12f}};
        targets.assign(eyes.size(), centre);
    }
    // MMORPGOLF_PREVIEW_CLOSE=POINT adds close (0.9 m in front of the point) and
    // seat (from the driver's eye, x = 0.3, 1.2 m up) views of that model point.
    const char* close_env = std::getenv("MMORPGOLF_PREVIEW_CLOSE");
    if (close_env != nullptr && model->points.count(close_env)) {
        const glm::vec3 spot = model->point(close_env);
        eyes.push_back(spot + glm::vec3(0, 0.15f, -0.9f)); names.push_back("close"); targets.push_back(spot);
        eyes.push_back({0.3f, 1.2f, spot.z - 0.8f}); names.push_back("seat"); targets.push_back(spot);
    }
    // MMORPGOLF_PREVIEW_DOORS=0..1 photographs a bus with its doors that far through their swing.
    const char* swing_env = std::getenv("MMORPGOLF_PREVIEW_DOORS");
    const float swing = swing_env != nullptr && model->kind == "hub_bus" ? std::clamp(static_cast<float>(std::atof(swing_env)), 0.0f, 1.0f) : 0.0f;
    bool ok = true;
    for (std::size_t view = 0; view < eyes.size(); ++view) {
        render_data frame;
        frame.world_props = &area.props; frame.trees_revision = 1 + view;
        frame.hole_signs = &boards;
        frame.camera_position = eyes[view];
        frame.camera_target = targets[view];
        frame.camera_fov_degrees = 50; frame.viewmodel_fov_degrees = 50;
        frame.area_extent = 80; frame.area_center = {0,2,0}; // backdrop ground at y=0
        frame.lighting = make_render_lighting(game, *light, sky, 0);
        frame.glow = light->colors.glow; frame.show_hud = false;
        // Allow the actual iris and white balance to settle for each viewpoint.
        for (int tick = 0; tick < 90; ++tick) {
            frame.clock_seconds = static_cast<float>(view * 400 + static_cast<std::size_t>(tick)) / 60;
            draw.render(frame, *text);
        }
        if (swing > 0.0f) {
            frame.bus_doors_open = true;
            const int swing_ticks = static_cast<int>(std::ceil(swing * model->number("door_swing_seconds") * 60.0f)) + (swing >= 1.0f ? 1 : 0);
            for (int tick = 1; tick <= swing_ticks; ++tick) {
                frame.clock_seconds = static_cast<float>(view * 400 + 90 + tick) / 60;
                draw.render(frame, *text);
            }
        }
        const auto path = std::filesystem::path(argv[2]) / (std::string(names[view]) + ".bmp");
        ok = save_screenshot(display.sdl_window(), path) && ok;
    }
    draw.shutdown(); display.shutdown();
    return ok ? 0 : 1;
}
