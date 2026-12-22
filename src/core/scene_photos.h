#pragma once

// A set of photos of staged views (MMORPGOLF_PHOTOS, app_photos.cpp): each
// view's camera, a cart parked in it and a shot traced through it, under
// every date, weather and hour the spec lists, and every combination of its
// setup dials, one picture each without the HUD. An address view is instead
// the game's own view from the address over the shot's ball. The
// course loads once per date (its trees' season); the weather, the hour and
// the setup change between frames. For the website's scene and swing, and
// for finding views. GL-free.

#include "game/weather.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

struct photo_cart {
    glm::vec2 at{0.0f};  // x, z: the ground under its seat's middle
    float yaw = 0.0f;    // radians, as yaw_direction
};

// A shot from `from` towards `toward`, at its club's stock setup but for
// what the spec's setup dials change, with no swing errors.
struct photo_shot {
    glm::vec2 from{0.0f};
    glm::vec2 toward{0.0f};
    std::string club;
};

// One of a shot setup's dials (shot_setup.h) and the steps photographed.
enum class photo_dial { face_open, ball_position, backswing };
struct photo_dial_step {
    std::string name;
    float value = 0.0f;  // face_open in radians
};
struct photo_setup_dial {
    photo_dial dial = photo_dial::face_open;
    std::vector<photo_dial_step> steps;
};

struct photo_view {
    std::string name;
    glm::vec2 eye{0.0f};          // x, z
    float eye_height = 0.0f;      // metres over the ground there
    glm::vec2 look_at{0.0f};      // x, z
    float look_height = 0.0f;     // metres over the ground there
    float fov_degrees = 0.0f;     // vertical
    std::optional<photo_cart> cart;
    std::optional<photo_shot> shot;
    // At address over the shot's ball, from my eyes looking down at it:
    // eye, look_at and fov_degrees are not used.
    bool address = false;
};

struct photo_date {
    std::string name;
    std::int64_t days = 0;  // since 1970-01-01
};

struct photo_weather {
    std::string name;
    weather_kind kind = weather_kind::clear;
    float wind_speed = 0.0f;           // m/s
    float wind_heading_degrees = 0.0f; // where it blows towards, as yaw
    float wetness = 0.0f;              // 0..1
};

struct photo_spec {
    std::string course;
    int frames_per_photo = 0;  // drawn before each picture is kept
    float tracer_width_scale = 1.0f;  // the flight line this much wider than in play
    std::vector<photo_view> views;
    std::vector<photo_date> dates;
    std::vector<photo_weather> weathers;
    std::vector<float> hours;  // 0..24 on the course's clock
    std::vector<photo_setup_dial> setup_dials;  // none: each shot at its stock setup
};

// One step of every setup dial, by index into each dial's steps.
using photo_setup = std::vector<std::size_t>;

// Every combination of `dials`' steps, the last dial changing fastest; one
// empty setup without dials.
std::vector<photo_setup> photo_setups(const std::vector<photo_setup_dial>& dials);

// None when anything is missing, out of range or a name is not a plain
// lowercase word (names make file names).
std::optional<photo_spec> parse_photo_spec(const std::string& text);

// "1830" for 18.5: the hour's file name part, to the minute.
std::string photo_hour_name(float hour);

// "<view>/<date>-<weather>-<hhmm>.bmp", relative to the output directory,
// with "-<step>" for each setup dial's step before ".bmp".
std::string photo_file_name(const photo_view& view, const photo_date& date, const photo_weather& weather, float hour,
                            const std::vector<photo_setup_dial>& dials = {}, const photo_setup& setup = {});
