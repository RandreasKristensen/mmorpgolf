#pragma once

// Golf relief shared by offline play and the authoritative server. A request
// chooses a rule and a drop point; it never chooses its penalty or reference.
#include "game/ball_kind.h"
#include "game/play_area.h"
#include "game/shot_simulation.h"
#include <array>
#include <cstddef>
#include <optional>
#include <vector>

enum class relief_kind { replay, lateral, back_on_line, bunker_outside };
struct relief_context {
    bool available = false;
    glm::vec3 previous{0.0f};
    bool previous_teed = false;
    bool required = false;
    bool crossed = false;
    glm::vec3 crossing{0.0f};
};
std::vector<relief_kind> relief_options(const play_area& area, const relief_context& context, const glm::vec3& ball);

struct relief_result {
    glm::vec3 position{0.0f};
    int penalty = 0;
    bool teed = false;
};
relief_context relief_after_shot(const play_area& area, const shot_setup& setup, const shot_result& result, bool teed);
std::optional<relief_result> resolve_relief(const play_area& area, const relief_context& context,
    const glm::vec3& ball, const glm::vec3& pin, ball_kind kind, relief_kind choice,
    const glm::vec3& drop, float club_length, const game_tuning& tuning);
// Ten floats on the ball row and C bridge; the same codec on both sides.
std::array<float, 10> relief_values(const relief_context& context);
relief_context relief_from_values(const float* values, std::size_t count);
