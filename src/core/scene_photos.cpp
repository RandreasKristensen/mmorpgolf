#include "core/scene_photos.h"

#include "game/json_util.h"
#include "game/sky_clock.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <glm/trigonometric.hpp>

namespace {
std::optional<float> bounded(const json& object, const char* key, const float min, const float max) {
    const std::optional<float> value = json_float(object, key);
    return value && *value >= min && *value <= max ? value : std::nullopt;
}

std::optional<float> bounded_or(const json& object, const char* key, const float fallback, const float min, const float max) {
    const std::optional<float> value = json_float_or(object, key, fallback);
    return value && *value >= min && *value <= max ? value : std::nullopt;
}

std::optional<std::string> plain_name(const json& object) {
    const std::optional<std::string> name = json_string(object, "name");
    const bool plain = name && !name->empty() &&
        std::all_of(name->begin(), name->end(), [](const char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
    return plain ? name : std::nullopt;
}

std::optional<photo_cart> parse_cart(const json& object) {
    const std::optional<glm::vec2> at = json_vec2(object, "at");
    const std::optional<float> yaw = bounded(object, "yaw_degrees", -360.0f, 360.0f);
    if (!at || !yaw) return std::nullopt;
    return photo_cart{*at, glm::radians(*yaw)};
}

std::optional<photo_shot> parse_shot(const json& object) {
    const std::optional<glm::vec2> from = json_vec2(object, "from");
    const std::optional<glm::vec2> toward = json_vec2(object, "toward");
    const std::optional<std::string> club = json_string(object, "club");
    if (!from || !toward || !club || club->empty()) return std::nullopt;
    return photo_shot{*from, *toward, *club};
}

// A dial and its steps: face_open_degrees -30..30, ball_position -1..1,
// backswing 0.05..1.2.
std::optional<photo_setup_dial> parse_setup_dial(const json& object) {
    const std::optional<std::string> name = json_string(object, "dial");
    photo_setup_dial dial;
    float low = 0.0f;
    float high = 0.0f;
    if (name && *name == "face_open_degrees") {
        dial.dial = photo_dial::face_open;
        low = -30.0f;
        high = 30.0f;
    } else if (name && *name == "ball_position") {
        dial.dial = photo_dial::ball_position;
        low = -1.0f;
        high = 1.0f;
    } else if (name && *name == "backswing") {
        dial.dial = photo_dial::backswing;
        low = 0.05f;
        high = 1.2f;
    } else {
        return std::nullopt;
    }
    const json* steps = json_array(object, "steps");
    if (steps == nullptr || steps->empty()) return std::nullopt;
    for (const json& step : *steps) {
        const std::optional<std::string> step_name = plain_name(step);
        const std::optional<float> value = bounded(step, "value", low, high);
        if (!step_name || !value) return std::nullopt;
        dial.steps.push_back(photo_dial_step{*step_name, dial.dial == photo_dial::face_open ? glm::radians(*value) : *value});
    }
    return dial;
}

std::optional<photo_view> parse_view(const json& object) {
    const std::optional<std::string> name = plain_name(object);
    const std::optional<glm::vec2> eye = json_vec2(object, "eye");
    const std::optional<float> eye_height = bounded(object, "eye_height_meters", 0.0f, 200.0f);
    const std::optional<glm::vec2> look_at = json_vec2(object, "look_at");
    const std::optional<float> look_height = bounded(object, "look_height_meters", -50.0f, 200.0f);
    const std::optional<float> fov = bounded(object, "fov_degrees", 10.0f, 120.0f);
    if (!name || !eye || !eye_height || !look_at || !look_height || !fov) return std::nullopt;
    const std::optional<bool> address = json_bool_or(object, "address", false);
    if (!address) return std::nullopt;
    photo_view view{*name, *eye, *eye_height, *look_at, *look_height, *fov, std::nullopt, std::nullopt, *address};
    if (const json* cart = json_object(object, "cart")) {
        view.cart = parse_cart(*cart);
        if (!view.cart) return std::nullopt;
    }
    if (const json* shot = json_object(object, "shot")) {
        view.shot = parse_shot(*shot);
        if (!view.shot) return std::nullopt;
    }
    if (view.address && !view.shot) return std::nullopt;
    return view;
}

std::optional<photo_date> parse_date(const json& object) {
    const std::optional<std::string> name = plain_name(object);
    const std::optional<std::string> text = json_string(object, "date");
    const std::optional<std::int64_t> days = text ? parse_civil_date(*text) : std::nullopt;
    if (!name || !days) return std::nullopt;
    return photo_date{*name, *days};
}

std::optional<photo_weather> parse_weather(const json& object) {
    const std::optional<std::string> name = plain_name(object);
    const std::optional<std::string> kind_name = json_string(object, "kind");
    const std::optional<weather_kind> kind = kind_name ? weather_kind_from_name(*kind_name) : std::nullopt;
    const std::optional<float> wind = bounded_or(object, "wind", 0.0f, 0.0f, 20.0f);
    const std::optional<float> heading = bounded_or(object, "wind_heading_degrees", 0.0f, -360.0f, 360.0f);
    const std::optional<float> wetness = bounded_or(object, "wetness", 0.0f, 0.0f, 1.0f);
    if (!name || !kind || !wind || !heading || !wetness) return std::nullopt;
    return photo_weather{*name, *kind, *wind, *heading, *wetness};
}

// `optional`: a missing key reads as none.
template <typename T, typename Read>
bool read_all(const json& root, const char* key, std::vector<T>& out, const Read& read, const bool optional = false) {
    if (optional && root.find(key) == root.end()) return true;
    const json* array = json_array(root, key);
    if (array == nullptr || array->empty()) return false;
    for (const json& element : *array) {
        std::optional<T> value = read(element);
        if (!value) return false;
        out.push_back(std::move(*value));
    }
    return true;
}
}

std::optional<photo_spec> parse_photo_spec(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    if (!root) return std::nullopt;
    photo_spec spec;
    const std::optional<std::string> course = json_string(*root, "course");
    const std::optional<int> frames = json_int(*root, "frames_per_photo");
    if (!course || course->empty() || !frames || *frames < 1 || *frames > 600) return std::nullopt;
    const std::optional<float> tracer = bounded_or(*root, "tracer_width_scale", 1.0f, 1.0f, 8.0f);
    if (!tracer) return std::nullopt;
    spec.course = *course;
    spec.frames_per_photo = *frames;
    spec.tracer_width_scale = *tracer;
    const bool read = read_all(*root, "views", spec.views, parse_view) && read_all(*root, "dates", spec.dates, parse_date) &&
        read_all(*root, "weathers", spec.weathers, parse_weather) &&
        read_all(*root, "hours", spec.hours, [](const json& value) {
            const std::optional<float> hour = json_float(value);
            return hour && *hour >= 0.0f && *hour < 24.0f ? hour : std::nullopt;
        }) && read_all(*root, "setup_dials", spec.setup_dials, parse_setup_dial, true);
    return read ? std::optional<photo_spec>(std::move(spec)) : std::nullopt;
}

std::string photo_hour_name(const float hour) {
    const int minutes = static_cast<int>(std::lround(hour * 60.0f)) % (24 * 60);
    char text[8];
    std::snprintf(text, sizeof(text), "%02d%02d", minutes / 60, minutes % 60);
    return text;
}

std::vector<photo_setup> photo_setups(const std::vector<photo_setup_dial>& dials) {
    std::vector<photo_setup> setups{photo_setup{}};
    for (const photo_setup_dial& dial : dials) {
        std::vector<photo_setup> longer;
        for (const photo_setup& setup : setups) {
            for (std::size_t step = 0; step < dial.steps.size(); ++step) {
                photo_setup next = setup;
                next.push_back(step);
                longer.push_back(std::move(next));
            }
        }
        setups = std::move(longer);
    }
    return setups;
}

std::string photo_file_name(const photo_view& view, const photo_date& date, const photo_weather& weather, const float hour,
                            const std::vector<photo_setup_dial>& dials, const photo_setup& setup) {
    std::string name = view.name + "/" + date.name + "-" + weather.name + "-" + photo_hour_name(hour);
    for (std::size_t i = 0; i < dials.size() && i < setup.size(); ++i) {
        name += "-" + dials[i].steps[setup[i]].name;
    }
    return name + ".bmp";
}
