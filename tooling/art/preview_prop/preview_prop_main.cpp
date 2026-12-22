// Repeatable photographs of a prop through the game's loader, lit prop
// renderer, board text and complete recording pipeline: the four inspection
// views, its rear, a close look at its board and, on request, a close-up; a
// club's head up close (MMORPGOLF_PREVIEW_CLUB), or the bag looked into as
// the game frames it, with where the cursor picks each club
// (MMORPGOLF_PREVIEW_BAG). The Python driver writes PNGs.
#include "core/window.h"
#include "core/screenshot.h"
#include "core/sky_frame.h"
#include "core/render_frame.h"
#include "core/render_gear.h"
#include "game/bag_view.h"
#include "renderer/bag_batch.h"
#include "renderer/prop_pieces.h"
#include "renderer/swing_club.h"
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
#include <fstream>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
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

namespace {
// One still of `frame` once the iris has settled.
bool photograph(renderer& draw, window& display, render_data frame, const text_assets& text, const lighting_palette& light,
                const game_state& game, const std::filesystem::path& path, const std::size_t view) {
    sky_controls sky; sky.pinned_hour = 14.5f;
    frame.area_extent = 80; frame.area_center = {0,2,0};
    frame.lighting = make_render_lighting(game, light, sky, 0);
    frame.glow = light.colors.glow; frame.show_hud = false;
    for (int tick = 0; tick < 90; ++tick) {
        frame.clock_seconds = static_cast<float>(view * 400 + static_cast<std::size_t>(tick)) / 60;
        draw.render(frame, text);
    }
    return save_screenshot(display.sdl_window(), path);
}

// A club's head: soled at its lie from in front, behind and its toe, and
// head up in the bag as a golfer looking in sees its stamp.
bool photograph_club(renderer& draw, window& display, const game_state& game, const text_assets& text,
                     const prop_catalog& props, const lighting_palette& light, const std::string& id, const char* output) {
    const prop_model& club = props.at(id);
    float loft = 0.0f;
    float lie = 60.0f;
    for (const club_definition& each : game.clubs) {
        if (each.model == id) { loft = each.spec.static_loft_degrees; lie = each.spec.lie_degrees; }
    }
    // Leant over at its lie so its sole lies flat, its lowest point just over the ground.
    glm::mat4 soled = glm::rotate(glm::mat4(1.0f), -glm::radians(90.0f - lie), glm::vec3(0, 0, 1));
    float lowest = 1e9f;
    prop_batch probe;
    append_club_model(probe, club, soled, loft, light.colors.glow);
    for (const prop_vertex& vertex : probe.opaque_vertices()) { lowest = std::min(lowest, vertex.position.y); }
    soled = glm::translate(glm::mat4(1.0f), glm::vec3(0, -lowest + 0.02f, 0)) * soled;
    const glm::vec3 head(soled * glm::vec4(club.point("face"), 1.0f));
    const prop_model& bag = props.at("golf_bag");
    const glm::mat4 in_bag = club_in_bag_frame(glm::translate(glm::mat4(1.0f), glm::vec3(0, -0.9f, 0)), bag, club);
    const glm::vec3 up_head(in_bag * glm::vec4(club.point("face"), 1.0f));
    struct shot { const char* name; glm::mat4 frame; glm::vec3 eye; glm::vec3 target; };
    const std::array<shot, 4> shots{{
        {"face", soled, head + glm::vec3(-0.12f, 0.08f, 0.3f), head},
        {"back", soled, head + glm::vec3(0.1f, 0.1f, -0.3f), head},
        {"toe", soled, head + glm::vec3(-0.32f, 0.06f, 0.02f), head},
        {"in_bag", in_bag, up_head + glm::vec3(0.0f, 0.3f, -0.08f), up_head},
    }};
    bool ok = true;
    for (std::size_t view = 0; view < shots.size(); ++view) {
        render_data frame;
        frame.handled_props.push_back(render_handled_prop{id, std::nullopt, shots[view].frame, shots[view].frame, 0.0f, 0.0f, loft, 1.0f, {}});
        frame.camera_position = shots[view].eye;
        frame.camera_target = shots[view].target;
        frame.camera_fov_degrees = 40; frame.viewmodel_fov_degrees = 40;
        ok = photograph(draw, display, frame, text, light, game,
                        std::filesystem::path(output) / (std::string(shots[view].name) + ".bmp"), view) && ok;
    }
    return ok;
}

// The bag set down and looked into as the game frames it, one club lifted,
// and the zone each club's head owns for the cursor (zones.txt: a club's
// index, or -1, per cell of a 160 by 120 grid over the picture, then each
// head's place); then the bag from its side.
bool photograph_bag(renderer& draw, window& display, game_state game, const text_assets& text, const prop_catalog& props,
                    const lighting_palette& light, const skill_catalog& skills, const char* output) {
    game.bag.where = bag_where::on_ground;
    game.bag.position = glm::vec3(0.0f);
    game.bag.yaw = 0.0f;
    game.player.position = glm::vec3(0.0f, 0.0f, -0.9f);
    game.player.yaw = 0.0f;
    game.carried_clubs.clear();
    bag_look look;
    look.highlighted = 6;
    look.open_seconds = 10.0f;
    look.lift_seconds = 10.0f;
    game.bag_view = look;
    render_data frame = make_render_data(game, text, skills, {}, props, 60, false);
    frame.my_figure.reset();
    bool ok = photograph(draw, display, frame, text, light, game, std::filesystem::path(output) / "bag_view.bmp", 0);
    int width = 1;
    int height = 1;
    SDL_GetWindowSize(display.sdl_window(), &width, &height);
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    const glm::mat4 view_proj = glm::perspective(glm::radians(frame.camera_fov_degrees), aspect, 0.1f, 1000.0f) *
        glm::lookAt(frame.camera_position, frame.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    std::ofstream zones(std::filesystem::path(output) / "zones.txt");
    for (int row = 0; row < 120; ++row) {
        for (int column = 0; column < 160; ++column) {
            const glm::vec2 at((static_cast<float>(column) + 0.5f) / 80.0f - 1.0f, 1.0f - (static_cast<float>(row) + 0.5f) / 60.0f);
            const std::optional<std::size_t> club = bag_club_at(view_proj, frame.bag_heads, at, aspect, std::nullopt);
            zones << (club ? static_cast<int>(*club) : -1) << (column + 1 < 160 ? ' ' : '\n');
        }
    }
    for (const auto& [slot, head] : frame.bag_heads) {
        const glm::vec4 clip = view_proj * glm::vec4(head, 1.0f);
        zones << "head " << slot << ' ' << clip.x / clip.w << ' ' << clip.y / clip.w << '\n';
    }
    game.bag_view.reset();
    render_data side = make_render_data(game, text, skills, {}, props, 60, false);
    side.my_figure.reset();
    side.camera_position = glm::vec3(-0.9f, 1.35f, -0.7f);
    side.camera_target = glm::vec3(0.0f, 0.85f, 0.0f);
    side.camera_fov_degrees = 45;
    ok = photograph(draw, display, side, text, light, game, std::filesystem::path(output) / "bag_side.bmp", 1) && ok;
    return ok;
}
}

int main(const int argc, char** argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: mmorpgolf-preview-prop PROP.json OUTPUT_DIRECTORY [BOARD_LABEL]\n"); return 2;
    }
    const std::string root = MMORPGOLF_ASSETS_DIR;
    const auto source = read_text_file(argv[1]);
    auto props = load_props(root);
    const std::string stem = std::filesystem::path(argv[1]).stem().string();
    // A model naming a base is read as the catalog resolved it.
    auto model = source ? parse_prop_from_text(*source) : std::nullopt;
    if (!model && props.props && props.props->count(stem) != 0) { model = props.props->at(stem); }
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
    if (model->kind == "club" && std::getenv("MMORPGOLF_PREVIEW_CLUB")) {
        const bool ok = photograph_club(draw, display, game, *text, *props.props, *light, id, argv[2]);
        draw.shutdown(); display.shutdown(); return ok ? 0 : 1;
    }
    if (model->kind == "bag" && std::getenv("MMORPGOLF_PREVIEW_BAG")) {
        const bool ok = photograph_bag(draw, display, game, *text, *props.props, *light, content.content->skills, argv[2]);
        draw.shutdown(); display.shutdown(); return ok ? 0 : 1;
    }
    if (model->kind == "wristwatch" && std::getenv("MMORPGOLF_PREVIEW_WRIST")) {
        const bool ok = photograph_wrist(draw, display, game, *text, *props.props, *light, content.content->skills, argv[2]);
        draw.shutdown(); display.shutdown(); return ok ? 0 : 1;
    }
    play_area area;
    const bool watch = model->kind == "wristwatch";
    // A cart is drawn as the game draws one (wheels, steering wheel), a bag
    // strapped on its passenger's side, its paint the first, with riders in
    // its passenger's seat and the rear seat behind the driver.
    const bool cart = model->kind == "cart";
    if (!cart) { area.props = {{id, watch ? glm::vec3(0, .08f, 0) : glm::vec3(0)}}; }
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
    const float fit = fixture ? std::clamp(std::max({extent.x, extent.y, extent.z}) / 4.0f, 0.25f, 3.0f) : cart ? 0.5f : 1.0f;
    const float centre_height = cart ? 0.9f : fixture ? std::max(0.3f, model->point("body_max").y * 0.45f) : model->kind == "hub_book" ? 1.0f : 1.5f;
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
        if (cart) {
            render_cart drawn = cart_on_ground(glm::vec3(0), 0.0f, *model, [](const glm::vec3&) { return 0.0f; });
            drawn.model = id;
            drawn.bags["passenger_bag"] = render_strapped_bag{"golf_bag", gear_paint{}, {}};
            frame.carts.push_back(drawn);
            const cart_pose pose{drawn.position, drawn.yaw};
            frame.avatar_eye_height = game.tuning.camera.walking_eye_height;
            for (const cart_seat seat : {cart_seat::passenger, cart_seat::behind_driver}) {
                render_remote_avatar rider;
                rider.position = seat_position(pose, seat, game.tuning.cart);
                rider.yaw = seat_yaw(pose, seat);
                rider.seated = true;
                rider.seat = seat;
                rider.player_id = static_cast<std::uint64_t>(seat) + 1;
                frame.remote_avatars.push_back(rider);
            }
        }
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
