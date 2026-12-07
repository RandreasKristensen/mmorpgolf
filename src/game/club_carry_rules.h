#pragma once

// The owner's carrying gate: one club, then two and three at total skill
// levels from player.json. Where spares are laid at address and how near
// they must be to pick up (world units). Shared by offline play and the server.

struct club_carry_tuning {
    int second_total_level = 0;
    int third_total_level = 0;
    float laid_behind = 0.0f;
    float laid_apart = 0.0f;
    float pickup_reach = 0.0f;
};

inline int carried_club_capacity(const int total_level, const club_carry_tuning& tuning) {
    return 1 + static_cast<int>(total_level >= tuning.second_total_level) +
        static_cast<int>(total_level >= tuning.third_total_level);
}
