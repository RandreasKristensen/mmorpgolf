#include "core/app.h"
#include "core/event_loop.h"
#include "core/scene_photos.h"
#include "core/startup_flow.h"
#include "core/startup_options.h"
#include "game/address_play.h"
#include "game/address_view.h"
#include "game/content_files.h"
#include "game/flight_line.h"
#include "game/green_flags.h"
#include "game/mode_dispatch.h"
#include "game/play_area.h"
#include "game/shot_ability.h"
#include "game/shot_setup.h"
#include "game/shot_simulation.h"
#include "game/weather.h"
#include "physics/vector_math.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <system_error>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace {
constexpr int photo_settle_window = 60;
constexpr int photo_settled_frames = 54;
constexpr float photo_quick_frame_seconds = 0.1f;
constexpr float photo_max_warmup_seconds = 300.0f;
// An address view's step up to the ball, in game frames of this length.
constexpr float photo_step_seconds = 1.0f / 60.0f;
constexpr int photo_max_step_frames = 600;

glm::vec3 on_ground(const play_area& area, const glm::vec2& at, const float height) {
    const glm::vec3 point(at.x, 0.0f, at.y);
    return glm::vec3(at.x, terrain_height(area, point) + height, at.y);
}

// The cup nearest `point`, the hole a staged shot plays towards.
std::size_t nearest_cup(const play_area& area, const glm::vec3& point) {
    std::size_t best = 0;
    float best_distance = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < area.cups.size(); ++i) {
        const float distance = glm::length(area.cups[i].centre - point);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

// `shot` as set up: its club's stock setup from its ball, aimed at its
// target, with `setup`'s steps of `dials`, within the club's limits. None
// for an unknown club.
std::optional<shot_setup> photo_shot_setup(const game_state& game, const photo_shot& shot,
                                           const std::vector<photo_setup_dial>& dials, const photo_setup& setup) {
    const club_definition* club = find_club(game.clubs, shot.club);
    if (club == nullptr) return std::nullopt;
    const glm::vec3 ball = resting_ball_position(game.area, glm::vec3(shot.from.x, 0.0f, shot.from.y),
                                                 game.tuning.scale.ball_physics_radius_meters);
    const float aim = yaw_towards(ball, glm::vec3(shot.toward.x, 0.0f, shot.toward.y));
    shot_setup result = stock_setup(*club, lie_at(game.area, ball), ball, aim, game.hand,
                                    natural_face_bias(*club, my_golfer(game).natural, game.tuning.golfer), game.tuning.setup);
    for (std::size_t i = 0; i < dials.size() && i < setup.size(); ++i) {
        const float value = dials[i].steps[setup[i]].value;
        switch (dials[i].dial) {
        case photo_dial::face_open: result.face_open = value; break;
        case photo_dial::ball_position: result.ball_position = value; break;
        case photo_dial::backswing: result.backswing = value; break;
        }
    }
    return clamped_setup(result, setup_limits_for(*club, game.tuning.setup));
}
}

void app::stage_photo_view(const photo_view& view) {
    game_.mode = game_mode::walking;
    game_.ball.reset();
    game_.my_flight_line = flight_line{};
    const glm::vec3 eye = on_ground(game_.area, view.eye, 0.0f);
    game_.player.position = anchor_on_terrain(game_.area, eye);
    game_.player.yaw = yaw_towards(eye, glm::vec3(view.look_at.x, 0.0f, view.look_at.y));
    if (view.cart) {
        game_.cart.pose = cart_pose{anchor_on_terrain(game_.area, glm::vec3(view.cart->at.x, 0.0f, view.cart->at.y)), view.cart->yaw};
        game_.cart.vertical.y = game_.cart.pose.position.y;
    }
}

void app::trace_photo_shot(const shot_setup& setup, const std::string& name) {
    game_.my_flight_line = flight_line{};
    if (game_.area.cups.empty()) return;
    // Played in still, dry air, so the line is the same under every weather.
    const glm::vec3 ahead = setup.ball_start + yaw_direction(setup.aim_angle) * 150.0f;
    const std::size_t hole = nearest_cup(game_.area, ahead);
    const shot_course course = make_shot_course(game_.area, hole, weather_state{}, game_.place,
                                                flags_in_of(game_.flags_out, game_.area.cups.size()), game_.tuning);
    const shot_result result = simulate_shot(setup, course, game_.tuning, game_.clubs);
    float apex = setup.ball_start.y;
    for (const glm::vec3& point : result.trajectory) {
        apex = std::max(apex, point.y);
        extend_flight_line(game_.my_flight_line, point, game_.tuning.flight_path);
    }
    // Where the staged shot ends, to aim it.
    SDL_Log("MMORPGOLF_PHOTOS: %s: the %s rests %.1f m away, %.1f m up at its highest", name.c_str(), setup.club_id.c_str(),
            glm::length(result.rest_position - setup.ball_start), apex - setup.ball_start.y);
}

bool app::address_photo(const shot_setup& setup) {
    if (game_.mode == game_mode::addressing && game_.ball && game_.ball->position == setup.ball_start) {
        game_.address.setup = setup;
        refresh_shot_preview(game_);
        return true;
    }
    // As I would: my ball down, the club in hand, a step behind the ball
    // looking along the aim, then up to it with the setup kept.
    const auto club = std::find_if(game_.clubs.begin(), game_.clubs.end(),
                                   [&](const club_definition& candidate) { return candidate.id == setup.club_id; });
    if (club == game_.clubs.end() || game_.area.cups.empty()) return false;
    game_.selected_club = static_cast<std::size_t>(club - game_.clubs.begin());
    const glm::vec3 ahead = setup.ball_start + yaw_direction(setup.aim_angle) * 150.0f;
    game_.ball = my_ball{nearest_cup(game_.area, ahead), setup.ball_start, 0, ball_place::at_rest};
    game_.kept_setup = setup;
    game_.player.position = anchor_on_terrain(game_.area, setup.ball_start - yaw_direction(setup.aim_angle) * 1.5f);
    game_.player.yaw = setup.aim_angle;
    game_.look = look_state{};
    step_up_to_ball(game_);
    for (int frame = 0; frame < photo_max_step_frames && !(game_.mode == game_mode::addressing && !game_.address.approaching); ++frame) {
        advance_game(game_input{}, photo_step_seconds, nullptr);
    }
    if (game_.mode != game_mode::addressing) return false;
    // Stepping up can change the club in hand (a warm-up's putter): the
    // setup's club, carried so the club display names it, looking down at
    // the ball and the face.
    game_.selected_club = static_cast<std::size_t>(club - game_.clubs.begin());
    if (std::find(game_.carried_clubs.begin(), game_.carried_clubs.end(), club->id) == game_.carried_clubs.end()) {
        game_.carried_clubs.insert(game_.carried_clubs.begin(), club->id);
    }
    game_.address.look = down_look(game_.tuning.camera);
    game_.address.snap.reset();
    game_.address.setup = setup;
    refresh_shot_preview(game_);
    return true;
}

bool app::run_photos(const startup_options& options) {
    const std::optional<std::string> text = read_text_file(options.photos_spec);
    const std::optional<photo_spec> spec = text ? parse_photo_spec(*text) : std::nullopt;
    if (!spec) {
        SDL_Log("MMORPGOLF_PHOTOS: cannot read the spec %s", options.photos_spec.c_str());
        return false;
    }
    const auto course = std::find_if(content_.courses.begin(), content_.courses.end(),
                                     [&](const course_definition& candidate) { return candidate.id == spec->course; });
    if (course == content_.courses.end()) {
        SDL_Log("MMORPGOLF_PHOTOS: no course %s", spec->course.c_str());
        return false;
    }
    photographing_ = true;
    const std::filesystem::path output(options.photos_output);
    for (const photo_view& view : spec->views) {
        std::error_code error;
        std::filesystem::create_directories(output / view.name, error);
        if (error) {
            SDL_Log("MMORPGOLF_PHOTOS: cannot make %s", (output / view.name).string().c_str());
            return false;
        }
    }

    const bool booted = menu_.flow == startup_flow::playing && game_.place.id == spec->course;
    std::optional<std::int64_t> loaded_date = booted ? options.game_date : std::nullopt;
    Uint64 previous = SDL_GetPerformanceCounter();
    const double frequency = static_cast<double>(SDL_GetPerformanceFrequency());
    int taken = 0;
    for (const photo_date& date : spec->dates) {
        if (loaded_date != date.days) {
            game_.play = play_mode::offline;
            if (!load_course(on_pinned_date(*course, date.days))) {
                SDL_Log("MMORPGOLF_PHOTOS: %s failed to load", spec->course.c_str());
                return false;
            }
            enter_playing(menu_);
            loaded_date = date.days;
        }
        sky_.pinned_date = date.days;
        const std::vector<photo_setup> setups = photo_setups(spec->setup_dials);
        for (const photo_view& view : spec->views) {
            stage_photo_view(view);
            // The view's shot set up as `setup`, traced or addressed.
            const auto set_up = [&](const photo_setup& setup) {
                if (!view.shot) return true;
                const std::optional<shot_setup> shot = photo_shot_setup(game_, *view.shot, spec->setup_dials, setup);
                if (!shot) {
                    SDL_Log("MMORPGOLF_PHOTOS: view %s: no club %s", view.name.c_str(), view.shot->club.c_str());
                    return false;
                }
                if (view.address) {
                    if (address_photo(*shot)) return true;
                    SDL_Log("MMORPGOLF_PHOTOS: view %s: could not step up to the ball", view.name.c_str());
                    return false;
                }
                trace_photo_shot(*shot, view.name);
                return true;
            };
            if (!set_up(setups.front())) return false;
            const camera_view camera{on_ground(game_.area, view.eye, view.eye_height),
                                     on_ground(game_.area, view.look_at, view.look_height), view.fov_degrees};
            // One frame from the view, kept at `keep` unless empty: how long it
            // took, or none once the run is stopped.
            const auto draw = [&](const std::filesystem::path& keep) -> std::optional<float> {
                keyboard_ = poll_events(keyboard_, pad_);
                input_ = keyboard_;
                if (input_.quit_requested || input_.escape.pressed) {
                    SDL_Log("MMORPGOLF_PHOTOS: stopped after %d photos", taken);
                    return std::nullopt;
                }
                const Uint64 counter = SDL_GetPerformanceCounter();
                const float dt = static_cast<float>(static_cast<double>(counter - previous) / frequency);
                previous = counter;
                game_.local_unix_ms = unix_now_ms();
                render_data data = make_frame(dt, true, nullptr, view.address ? std::nullopt : std::optional<camera_view>(camera));
                data.show_hud = false;
                data.flight_path_width_share *= spec->tracer_width_scale;
                if (!view.address) {
                    data.my_figure.reset();
                    data.camera_fov_degrees = view.fov_degrees;
                }
                photo_path_ = keep;
                present_frame(data, nullptr);
                return dt;
            };
            // A newly loaded course or a new place streams in over minutes:
            // no picture until most recent frames have run quickly, or for
            // at most photo_max_warmup_seconds.
            sky_.pinned_hour = spec->hours.front();
            std::deque<bool> recent;
            int quick = 0;
            for (float waited = 0.0f; waited < photo_max_warmup_seconds;) {
                const std::optional<float> seconds = draw({});
                if (!seconds) return false;
                waited += *seconds;
                recent.push_back(*seconds < photo_quick_frame_seconds);
                quick += recent.back() ? 1 : 0;
                if (static_cast<int>(recent.size()) > photo_settle_window) {
                    quick -= recent.front() ? 1 : 0;
                    recent.pop_front();
                }
                if (static_cast<int>(recent.size()) == photo_settle_window && quick >= photo_settled_frames) break;
            }
            for (const photo_weather& weather : spec->weathers) {
                game_.weather_override.reset();
                weather_state held = coupled_weather(
                    with_weather_kind(course_weather_at(game_, shot_unix_ms(game_)), weather.kind, game_.tuning.weather),
                    game_.tuning.weather);
                held.wetness = weather.wetness;
                held.wind = yaw_direction(glm::radians(weather.wind_heading_degrees)) * weather.wind_speed;
                game_.weather_override = held;
                game_.weather = course_weather_at(game_, shot_unix_ms(game_));
                weather_shown_ = weather_presentation{};
                for (const float hour : spec->hours) {
                    sky_.pinned_hour = hour;
                    for (const photo_setup& setup : setups) {
                        if (!set_up(setup)) return false;
                        const std::filesystem::path keep =
                            output / photo_file_name(view, date, weather, hour, spec->setup_dials, setup);
                        for (int frame = 0; frame < spec->frames_per_photo; ++frame) {
                            const bool last = frame + 1 == spec->frames_per_photo;
                            if (!draw(last ? keep : std::filesystem::path{})) return false;
                        }
                        ++taken;
                    }
                }
            }
        }
    }
    SDL_Log("MMORPGOLF_PHOTOS: %d photos in %s", taken, output.string().c_str());
    return !photo_failed_;
}
