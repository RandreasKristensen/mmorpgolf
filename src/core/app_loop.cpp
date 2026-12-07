// The normal app loop and delivery of its completed frame records.
#include "core/touchpad_drag.h"
#include "core/app.h"
#include "core/benchmark_driver.h"
#include "audio/sound_ids.h"
#include "core/event_loop.h"
#include "core/key_bindings.h"
#include "core/play_screen.h"
#include "core/render_gear.h"
#include "game/settings.h"
#include "game/text_ids.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>

#include <glm/gtc/matrix_transform.hpp>

std::int64_t app::unix_now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void app::advance_game(const game_input& input, const float dt, frame_profile* profile) {
    const profile_scope timer(profile, profile_stage::update_game);
    if (benchmark_) { benchmark_->launch_if_due(game_); }
    update_game(game_, input, dt, profile);
}

void app::update_round(const float dt, frame_profile* profile) {
    game_.hand = setting_value(menu_.settings, *find_setting(content_.settings, setting_handedness)) != 0
        ? handedness::left
        : handedness::right;
    game_.favourite_colour = static_cast<std::uint8_t>(
        setting_value(menu_.settings, *find_setting(content_.settings, setting_favourite_colour)));
    game_.height_cm = setting_value(menu_.settings, *find_setting(content_.settings, setting_height));
    game_.tracer_colour = static_cast<std::uint8_t>(
        setting_value(menu_.settings, *find_setting(content_.settings, setting_tracer_colour)));
    // Two fingers on a touchpad are the right button held and dragged.
    const input_state keys = with_touchpad_drag(input_, touchpad_, game_.tuning.setup, dt);
    // A screen toggled open (the book, my bag) frees the cursor, as right held on foot or in a seat does over the
    // effect shelf and the radio; its counts never turn the look.
    effect_cursor_ = next_effect_cursor(effect_cursor_, wants_effect_cursor(game_, keys.mouse_right.is_down, book_.open));
    std::optional<glm::vec2> cursor;
    if (effect_cursor_.freed) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        cursor = mouse_clip_position(keys, width, height);
    }
    book_contents book;
    if (book_.open || book_.openness > 0.0f || keys.key_v.pressed) {
        book = make_book(game_, book_sources{text_, content_.skills, game_.course_names});
    }
    if (update_book(book_, keys, cursor, game_, book, dt)) {
        audio_.play(sound_book_page);
    }
    // Both hands hold the open book: the mouse's buttons are its.
    input_state played = god_.open ? without_god_menu_keys(keys) : keys;
    if (book_.open) {
        played.mouse_left = {};
        played.mouse_right = {};
    }
    game_input input = game_input_from_keys(played, look_blocked(effect_cursor_) ? 0.0f : mouse_look_radians(),
                                          game_.tuning.setup, game_.bag_view.has_value());
    // Looking into my bag, the club head under the freed cursor, as last drawn.
    if (game_.bag_view && cursor) {
        input.bag_pointed = bag_club_at(bag_view_proj_, bag_heads_, *cursor, bag_aspect_);
    }
    advance_game(input, dt, profile);
    set_mouse_captured(window_.sdl_window(), !benchmark_ && !effect_cursor_.freed);
    set_text_input_enabled(window_.sdl_window(), false);
    if (game_.save_requested) {
        save_progress();
    }
    if (game_.knocked_out) {
        game_.knocked_out = false;
        return_to_menu();
        menu_.message_key = text_menu_knocked_out;
        return;
    }

    render_data data = make_frame(dt, false, profile, benchmark_ ? benchmark_->camera() : std::nullopt);
    bag_heads_ = data.bag_heads;
    if (!bag_heads_.empty()) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        bag_aspect_ = static_cast<float>(width) / static_cast<float>(std::max(1, height));
        bag_view_proj_ = glm::perspective(glm::radians(std::max(1.0f, data.camera_fov_degrees)), bag_aspect_, 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    data.book = book_render(book_, book, cursor);
    data.effect_cursor = cursor;
    update_radio(data, dt);
    play_game_audio();
    present_frame(data, profile);
}

void app::run(const frame_profile_sink& sink) {
    const frame_profile_sink publish = [&](const frame_profile& frame) {
        publish_profile(profiler_, frame);
        if (sink) { sink(frame); }
    };
    Uint64 previous_counter = SDL_GetPerformanceCounter();
    const double counter_frequency = static_cast<double>(SDL_GetPerformanceFrequency());

    while (running_) {
        if (benchmark_ && !benchmark_->prepare(game_, sky_, god_, profiler_.next_frame)) { break; }
        if (benchmark_ && benchmark_->entering()) { weather_shown_ = {}; camera_transition_ = {}; }
        const Uint64 counter = SDL_GetPerformanceCounter();
        const float dt = static_cast<float>(static_cast<double>(counter - previous_counter) / counter_frequency);
        previous_counter = counter;

        profiler_.enabled = god_.show_profiler || static_cast<bool>(sink);
        frame_profile* profile = profiler_begin_frame(profiler_);
        renderer_.begin_profile(profile);
        input_ = poll_events(input_);
        if (input_.quit_requested) {
            running_ = false;
        }
        if (benchmark_) { input_ = benchmark_->keys(); }
        game_.local_unix_ms = unix_now_ms();
        update_look(dt);
        run_god_menu(god_, sky_, game_, god_menu_keys_of(look_tuning_.open ? without_god_menu_keys(input_) : input_));
        sky_ = scrub_sky(sky_, god_.show_profiler && input_.key_t.is_down, dt);

        if (menu_.flow == startup_flow::touring) {
            update_tour(dt, profile);
        } else if (menu_.flow != startup_flow::playing) {
            update_menu(dt, profile);
        } else if (const play_frame frame = play_frame_for(game_, menu_.pause_active, input_.escape.pressed);
                   frame.screen == play_screen::hub_menu) {
            update_hub_menu(dt, profile);
        } else if (frame.screen == play_screen::results) {
            set_mouse_captured(window_.sdl_window(), false);
            if (input_.enter.pressed || input_.space.pressed || input_.escape.pressed) {
                audio_.play(sound_ui_select);
                game_.results_dismissed = true;
            }
            if (frame.world_updates) {
                advance_game(game_input{}, dt, profile);
                play_game_audio();
            }
            render_data data = make_frame(dt, menu_.flow != startup_flow::playing, profile);
            present_frame(data, profile);
        } else if (frame.screen == play_screen::pause) {
            if (frame.world_updates) {
                advance_game(game_input{}, dt, profile);
            }
            update_pause_menu(dt, profile);
        } else {
            update_round(dt, profile);
        }
#if MMORPGOLF_NET
        if (online_) {
            online_->update(game_);
            watch_online_round();
        }
#endif
        for (const sync_breach& breach : game_.motion_sync.reports) {
            SDL_Log("Sync breach %s: predicted (%.4f, %.4f, %.4f), row (%.4f, %.4f, %.4f), ack %.9f, refusal %s",
                    breach.thing.c_str(), breach.predicted.x, breach.predicted.y, breach.predicted.z,
                    breach.authoritative.x, breach.authoritative.y, breach.authoritative.z,
                    breach.ack, breach.refusal.c_str());
        }
        game_.motion_sync.reports.clear();
        audio_.radio().update();
        if (profile) {
            profile->frame_ms = static_cast<float>((SDL_GetPerformanceCounter() - counter) * 1000.0 / counter_frequency);
            profile->memory = sample_process_memory();
            profile->course_load_ms = course_load_ms_;
            profile->course_bake_ms = course_bake_ms_;
            if (benchmark_) { benchmark_->advance(profile->frame_ms); }
            renderer_.finish_profile(publish);
        }
    }

    renderer_.flush_profiles(publish);
    save_progress();
}
