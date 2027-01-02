#include "own_view_review_check.h"

#include "game/address_view.h"
#include "game/carried_clubs.h"
#include "game/course_session.h"
#include "game/flag_play.h"
#include "game/game_input.h"
#include "game/golf_bag.h"
#include "game/shot_simulation.h"
#include "game/sky_clock.h"
#include "physics/vector_math.h"
#include "picture_rig.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {
constexpr int review_lines = 480;
constexpr int review_window_height = 1080;

void step(game_state& state, const game_input& input, const int frames = 1) {
    for (int i = 0; i < frames; ++i) { update_game(state, input, 0.02f); }
}

// F tapped: pressed, held a frame, let go.
void tap_f(game_state& state) {
    game_input press;
    press.interact = true;
    press.interact_held = true;
    step(state, press);
    game_input release;
    release.interact_released = true;
    step(state, release);
}

// Over my ball with `club_id` in hand, looking down at it.
game_state addressing(const game_state& teed, const std::string& club_id) {
    game_state state = teed;
    apply_carried_clubs(state, club_inventory{{club_id}, 0});
    tap_f(state);
    state.address.look = down_look(state.tuning.camera);
    step(state, game_input{});
    return state;
}

// Walking, my watch held up, looking `pitch` radians up.
game_state reading_watch(const game_state& teed, const float pitch) {
    game_state state = teed;
    game_input hold;
    hold.watch_held = true;
    step(state, hold);
    // The raise runs on the clock, not on frames.
    state.local_unix_ms += 2000;
    state.look.pitch = pitch;
    step(state, hold);
    return state;
}

// Walking with `holding` (or a flag) in my other hand, looking down and `turn` radians round to it.
game_state carrying(const game_state& teed, const care_hold holding, const bool flag, const float pitch, const float turn) {
    game_state state = teed;
    state.care = care_hands{holding, 0};
    if (flag) {
        flag_out out;
        out.carrier = my_flag_account(state);
        state.flags_out = {out};
    }
    state.look.pitch = pitch;
    state.look.head_yaw = turn;
    return state;
}

// Walking, my compass held up, looking down at it.
game_state reading_compass(const game_state& teed) {
    game_state state = teed;
    game_input hold;
    hold.compass_held = true;
    step(state, hold);
    state.local_unix_ms += 2000;
    state.look.pitch = -0.35f;
    step(state, hold);
    return state;
}

// A metre behind my bag on my cart, looking into it, eased all the way down.
game_state into_bag(const game_state& teed) {
    game_state state = teed;
    state.player.position = bag_position(state) - yaw_direction(state.cart.pose.yaw) * 1.0f;
    state.player.position.y = terrain_height(state.area, state.player.position);
    state.player.yaw = state.cart.pose.yaw;
    tap_f(state);
    step(state, game_input{}, 40);
    return state;
}
}

bool run_own_view_review(const check_course& course, const game_content& content, const lighting_palette& palette,
                         const std::string& asset_root, SDL_Window* window, const own_view_review_options& options) {
    std::error_code made;
    std::filesystem::create_directories(options.out, made);
    picture_rig rig;
    if (!rig.init(window, course, content, palette, asset_root, review_window_height, review_lines)) { return false; }
    game_state teed = course.game;
    tee_up(teed, 0, false);
    std::vector<std::pair<std::string, game_state>> views;
    for (const char* club : {"driver", "seven_iron", "putter"}) {
        views.emplace_back(std::string("address_") + club, addressing(teed, club));
    }
    views.emplace_back("watch_ahead", reading_watch(teed, 0.0f));
    views.emplace_back("watch_up", reading_watch(teed, 0.6f));
    views.emplace_back("bag", into_bag(teed));
    views.emplace_back("compass", reading_compass(teed));
    views.emplace_back("club", carrying(teed, care_hold::none, false, -1.35f, 0.0f));
    views.emplace_back("rake", carrying(teed, care_hold::rake, false, -1.35f, 0.0f));
    views.emplace_back("flag", carrying(teed, care_hold::none, true, -0.95f, 0.0f));
    views.emplace_back("bottle", carrying(teed, care_hold::sand_bottle, false, -0.95f, 0.0f));
    std::printf("  own view review %s\n", options.label.c_str());
    rig.set_conditions(13.0f, false, shown_target(teed.weather));
    bool ok = true;
    for (const auto& [name, state] : views) {
        rig_camera camera;
        camera.game = &state;
        camera.clock_seconds = 3.0f;
        camera.watch_clock = "13:00";
        rig_capture capture;
        for (int frame = 0; frame < 3; ++frame) { capture = rig.capture(camera); }
        if (capture.scene.empty()) {
            ok = false;
            continue;
        }
        const std::string file = options.label + "_" + name;
        ok = write_scene_bmp(options.out / (file + "_scene.bmp"), capture.scene, capture.scene_width, capture.scene_height) && ok;
        // The window's pixels are already as shown.
        std::vector<std::array<std::uint8_t, 3>> shown;
        shown.reserve(capture.final_picture.size());
        for (const glm::vec4& pixel : capture.final_picture) {
            const auto byte = [](const float value) { return static_cast<std::uint8_t>(std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))); };
            shown.push_back({byte(pixel.r), byte(pixel.g), byte(pixel.b)});
        }
        ok = write_check_bmp(options.out / (file + "_tv.bmp"), capture.final_width, capture.final_height, shown) && ok;
    }
    rig.shutdown();
    return ok;
}
