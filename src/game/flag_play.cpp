#include "game/flag_play.h"

#include "game/game_state.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "game/motion_sync.h"
#include "physics/vector_math.h"

namespace {
// A flag in hand is held at the hip, its foot clear of the ground.
constexpr float held_side_meters = 0.3f;
constexpr float held_foot_lift_meters = 0.25f;
}

std::uint64_t my_flag_account(const game_state& state) {
    return is_online(state) ? state.online.account_id : 0;
}

bool carrying_flag(const game_state& state) {
    return flag_in_hands(state.flags_out, my_flag_account(state)) != nullptr;
}

std::optional<flag_action> my_flag_action(const game_state& state) {
    if (!on_foot(state) || state.care.holding != care_hold::none) { return std::nullopt; }
    return flag_action_at(state.flags_out, state.area, state.player.position, my_flag_account(state),
                          state.tuning.player.flag_reach, state.tuning);
}

std::optional<glm::vec3> carried_flag_foot(const game_state& state, const std::uint64_t carrier) {
    glm::vec3 feet = state.player.position;
    float yaw = state.player.yaw;
    if (carrier != my_flag_account(state)) {
        const auto avatar = state.remote_avatars.find(carrier);
        if (avatar == state.remote_avatars.end()) { return std::nullopt; }
        feet = avatar->second.position;
        yaw = avatar->second.yaw;
    }
    const float unit = state.tuning.scale.meters_per_world_unit;
    const glm::vec3 right = -yaw_left(yaw_direction(yaw));
    return feet + right * (held_side_meters / unit) + world_up * (held_foot_lift_meters / unit);
}

void handle_flag_here(game_state& state) {
    if (const std::optional<flag_action> action = my_flag_action(state)) {
        send_motion_now(state);
        record_flag_action(state, *action);
    }
}
