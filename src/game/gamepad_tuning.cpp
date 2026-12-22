#include "game/gamepad_tuning.h"

#include "game/json_util.h"

#include <utility>

std::optional<gamepad_tuning> parse_gamepad_tuning_from_text(const std::string& text) {
    const std::optional<json> root = parse_json(text);
    if (!root) { return std::nullopt; }
    gamepad_tuning tuning;
    const std::pair<const char*, float*> fields[] = {
        {"stick_dead_zone", &tuning.stick_dead_zone},
        {"stick_press", &tuning.stick_press},
        {"stick_release", &tuning.stick_release},
        {"run_tilt", &tuning.run_tilt},
        {"trigger_press", &tuning.trigger_press},
        {"trigger_release", &tuning.trigger_release},
        {"look_counts_per_second", &tuning.look_counts_per_second},
        {"look_curve_power", &tuning.look_curve_power},
        {"pull_counts_per_second", &tuning.pull_counts_per_second},
        {"flick_swipes", &tuning.flick_swipes},
        {"cursor_heights_per_second", &tuning.cursor_heights_per_second},
        {"touchpad_units_across", &tuning.touchpad_units_across},
        {"touchpad_height_share", &tuning.touchpad_height_share},
        {"touchpad_split", &tuning.touchpad_split},
    };
    for (const auto& [key, field] : fields) {
        const std::optional<float> value = json_float(*root, key);
        if (!value) { return std::nullopt; }
        *field = *value;
    }
    const bool ordered = tuning.stick_dead_zone < tuning.stick_release && tuning.stick_release < tuning.stick_press &&
        tuning.stick_press < tuning.run_tilt && tuning.run_tilt <= 1.0f && tuning.trigger_release < tuning.trigger_press;
    if (!ordered || tuning.touchpad_height_share <= 0.0f || tuning.touchpad_split <= 0.0f || tuning.touchpad_split >= 1.0f) { return std::nullopt; }
    return tuning;
}
