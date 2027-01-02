// The normal app loop and delivery of its completed frame records.
#include "core/touchpad_drag.h"
#include "core/app.h"
#include "core/benchmark_driver.h"
#include "core/controls_screen.h"
#include "audio/sound_ids.h"
#include "core/event_loop.h"
#include "core/key_bindings.h"
#include "core/mouse_cursor.h"
#include "core/play_screen.h"
#include "core/render_gear.h"
#include "game/golf_cart.h"
#include "renderer/course_map_layout.h"
#include "game/settings.h"
#include "game/text_ids.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>


std::int64_t app::unix_now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

input_state app::with_controller(const float dt) {
    SDL_Window* window = window_.sdl_window();
    pad_place place;
    place.cursor_shown = !SDL_GetWindowRelativeMouseMode(window);
    const bool playing = menu_.flow == startup_flow::playing &&
        play_frame_for(game_, menu_.pause_active, false, book_.open).screen == play_screen::round;
    if (!playing) {
        place.layout = pad_layout::menu;
    } else if (book_.open || game_.bag_view) {
        place.layout = pad_layout::panel;
    } else if (game_.mode == game_mode::addressing) {
        place.layout = pad_layout::address;
    } else if (game_.course_map_active) {
        place.layout = pad_layout::map;
    } else if (game_.relief) {
        place.layout = pad_layout::relief;
    } else if (driving_cart(game_)) {
        place.layout = pad_layout::wheel;
    } else {
        place.layout = pad_layout::on_foot;
    }
    pad_frame frame = with_gamepad(keyboard_, pad_, pad_memory_, place, content_.gamepad, game_.tuning.setup, dt);
    // The prompts name the keys or buttons of whichever was played last.
    if (frame.used) { note_controls_played(menu_.played, *frame.used, keyboard_); }
    if (frame.used && *frame.used != prompts_) {
        prompts_ = *frame.used;
        text_.strings = prompts_ == input_device::pad ? pad_strings_ : keyboard_strings_;
    }
    if (place.cursor_shown && frame.cursor_travel != glm::vec2(0.0f)) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window, &width, &height);
        // Zoomed into the map the right stick looks over it; a click held drags it by the cursor.
        if (place.layout == pad_layout::map && game_.course_map_view.zoom > 1.0f && !frame.input.mouse_left.is_down) {
            frame.input.map_drag = -frame.cursor_travel * static_cast<float>(height);
            return frame.input;
        }
        const glm::vec2 from(keyboard_.mouse_x, keyboard_.mouse_y);
        const glm::vec2 to = glm::clamp(from + frame.cursor_travel * static_cast<float>(height), glm::vec2(0.0f),
                                        glm::vec2(width - 1, height - 1));
        SDL_WarpMouseInWindow(window, to.x, to.y);
        keyboard_.mouse_x = frame.input.mouse_x = static_cast<int>(std::lround(to.x));
        keyboard_.mouse_y = frame.input.mouse_y = static_cast<int>(std::lround(to.y));
        // Moved, so the menus' hover follows it.
        frame.input.mouse_dx += to.x - from.x;
        frame.input.mouse_dy += to.y - from.y;
    }
    return frame.input;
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
    // Two fingers on a touchpad are the right button held and dragged: in my bag they step it, and where
    // the right button frees the cursor they move it.
    const touchpad_use touch = game_.bag_view ? touchpad_use::bag
        : game_.course_map_active && !book_.open
        ? (game_.course_map_view.zoom > 1.0f ? touchpad_use::map_zoomed : touchpad_use::map)
        : wants_effect_cursor(game_, true, book_.open) ? touchpad_use::pointer : touchpad_use::drag;
    input_state keys = with_touchpad_drag(input_, touchpad_, game_.tuning.setup, touch, dt);
    // A screen toggled open (the book, my bag) frees the cursor, as right held on foot or in a seat does over the
    // effect shelf and the radio; its counts never turn the look.
    effect_cursor_ = next_effect_cursor(effect_cursor_, wants_effect_cursor(game_, keys.mouse_right.is_down, book_.open));
    std::optional<glm::vec2> cursor;
    float aspect = 1.0f;
    if (effect_cursor_.freed) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        // Once the capture has let the cursor go.
        if (touch == touchpad_use::pointer && input_.touchpad_travel != glm::vec2(0.0f) &&
            !SDL_GetWindowRelativeMouseMode(window_.sdl_window())) {
            const glm::vec2 to = glm::clamp(glm::vec2(input_.mouse_x, input_.mouse_y) +
                                                touchpad_counts(input_.touchpad_travel, game_.tuning.setup),
                                            glm::vec2(0.0f), glm::vec2(width - 1, height - 1));
            SDL_WarpMouseInWindow(window_.sdl_window(), to.x, to.y);
            keyboard_.mouse_x = input_.mouse_x = keys.mouse_x = static_cast<int>(to.x);
            keyboard_.mouse_y = input_.mouse_y = keys.mouse_y = static_cast<int>(to.y);
        }
        cursor = mouse_clip_position(keys, width, height);
        aspect = static_cast<float>(width) / static_cast<float>(std::max(1, height));
    }
    book_contents book;
    if (book_.open || book_.openness > 0.0f || keys.key_v.pressed) {
        book = make_book(game_, book_sources{text_, content_.skills, game_.course_names});
    }
    const bool book_was_open = book_.open;
    input_state book_keys = keys;
    if (game_.course_map_active) { book_keys.escape = {}; }
    if (update_book(book_, book_keys, cursor, game_, book, dt)) {
        audio_.play(sound_book_page);
    }
    // Both hands hold the open book: the mouse's buttons are its.
    input_state played = god_.open ? without_god_menu_keys(keys) : keys;
    if (book_was_open || book_.open) {
        if (!game_.course_map_active) { played.escape = {}; }
        played.mouse_left = {};
        played.mouse_right = {};
    }
    game_input input = game_input_from_keys(played, look_blocked(effect_cursor_) ? 0.0f : mouse_look_radians(),
                                          game_.tuning.setup, game_.bag_view.has_value(), game_.course_map_active && !book_.open);
    input.pointing = effect_cursor_.freed;
    if (game_.course_map_active && cursor) {
        const auto& picture = renderer_.picture();
        const overlay_grid grid{picture.ui_width, picture.ui_height};
        input.map_pointer = course_map_paper_point(game_.area.holes_outline, *cursor, grid);
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        const glm::vec2 dragged = map_drag_pixels(played) * glm::vec2(2.0f, -2.0f) / glm::vec2(std::max(1, width), std::max(1, height));
        input.map_pan = course_map_paper_travel(game_.area.holes_outline, dragged, grid);
    }
    // Looking into my bag, the club under the freed cursor, as last drawn: only
    // as the cursor moves or clicks, so a still one never fights the keys or
    // the view easing down. A click off every club takes none.
    if (game_.bag_view && cursor) {
        const bool moved = bag_cursor_ && glm::length(*cursor - *bag_cursor_) > 0.001f;
        const auto& picture = renderer_.picture();
        const auto slot = carried_club_slot_at({picture.ui_width, picture.ui_height}, bag_slots_, *cursor);
        if (slot && played.mouse_left.pressed) { input.bag_slot_clicked = slot; }
        if (slot && played.mouse_right.pressed) { input.bag_return_slot = slot; }
        if (slot) { input.take_club = false; }
        if (!slot && (moved || played.mouse_left.pressed)) {
            input.bag_pointed = bag_club_at(bag_view_proj_, bag_heads_, *cursor, aspect, game_.bag_view->highlighted);
        }
        if (keys.mouse_left.pressed && !input.bag_pointed) { input.take_club = false; }
    }
    bag_cursor_ = game_.bag_view ? cursor : std::nullopt;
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
    bag_slots_ = game_.bag_view ? data.carried_clubs : std::vector<render_carried_club>{};
    if (!bag_heads_.empty()) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window_.sdl_window(), &width, &height);
        bag_view_proj_ = glm::perspective(glm::radians(std::max(1.0f, data.camera_fov_degrees)),
                                          static_cast<float>(width) / static_cast<float>(std::max(1, height)), 0.1f, 1000.0f) *
            glm::lookAt(data.camera_position, data.camera_target, glm::vec3(0.0f, 1.0f, 0.0f));
    }
    data.book = book_render(book_, book, cursor);
    data.mouse_on_clickable = cursor && (book_clickable_at(book_, book, *cursor) ||
                                         (game_.bag_view && (bag_club_at(bag_view_proj_, bag_heads_, *cursor, aspect, std::nullopt) ||
                                             carried_club_slot_at({renderer_.picture().ui_width, renderer_.picture().ui_height}, bag_slots_, *cursor))));
    data.effect_cursor = cursor;
    update_radio(data, dt);
    play_game_audio();
    present_frame(data, profile);
}

void app::show_mouse_cursor(render_data& data) const {
    SDL_Window* window = window_.sdl_window();
    std::optional<glm::vec2> mouse;
    if (!benchmark_ && !photographing_ && screenshot_path_.empty() && !SDL_GetWindowRelativeMouseMode(window) && SDL_GetMouseFocus() == window) {
        int width = 1;
        int height = 1;
        SDL_GetWindowSize(window, &width, &height);
        mouse = mouse_clip_position(input_, width, height);
    }
    data.mouse_cursor = mouse_cursor_for(content_.cursor, menu_.settings, content_.settings, data, mouse);
    if (data.mouse_cursor) {
        SDL_HideCursor();
    } else {
        SDL_ShowCursor();
    }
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
        keyboard_ = poll_events(keyboard_, pad_);
        input_ = with_controller(dt);
        if (input_.quit_requested) {
            running_ = false;
        }
        if (benchmark_) { input_ = benchmark_->keys(); }
        game_.local_unix_ms = unix_now_ms();
        if (input_.escape.pressed && (look_tuning_.open || god_.open)) {
            if (look_tuning_.open) { look_tuning_.open = false; }
            else { god_.open = false; }
            input_.escape.pressed = false;
        }
        update_look(dt);
        run_god_menu(god_, sky_, game_, god_menu_keys_of(look_tuning_.open ? without_god_menu_keys(input_) : input_));
        sky_ = scrub_sky(sky_, god_.show_profiler && input_.key_t.is_down, dt);

        if (menu_.flow == startup_flow::touring) {
            update_tour(dt, profile);
        } else if (menu_.flow != startup_flow::playing) {
            update_menu(dt, profile);
        } else if (const play_frame frame = play_frame_for(game_, menu_.pause_active, input_.escape.pressed, book_.open);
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
            if (online_->refresh_catalog(catalog_)) {
                for (const auto& option : catalog_.courses) game_.course_names[option.course.id] = option.course.name;
            }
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
