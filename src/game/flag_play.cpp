#include "game/flag_play.h"

#include "game/address_play.h"
#include "game/address_view.h"
#include "game/body_shape.h"
#include "game/game_state.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "game/motion_sync.h"
#include "physics/vector_math.h"

#include <cmath>

namespace {
// In a cart a flag is held upright, its foot clear of the floor; on foot
// gripped this share up its pole and below the wrist, its tip raised so the
// cloth hangs clear of the ground.
constexpr float held_foot_lift_meters = 0.25f;
constexpr float held_grip_share = 0.5f;
constexpr float held_grip_below_wrist_meters = 0.05f;
constexpr float held_tip_rise = 0.15f;  // radians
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

std::optional<carried_flag> carried_flag_at(const game_state& state, const std::uint64_t carrier, const float length_meters) {
    bool walking = on_foot(state);
    glm::vec3 feet = state.player.position;
    float yaw = state.player.yaw;
    handedness hand = state.hand;
    if (carrier != my_flag_account(state)) {
        const auto avatar = state.remote_avatars.find(carrier);
        if (avatar == state.remote_avatars.end()) { return std::nullopt; }
        feet = avatar->second.position;
        yaw = avatar->second.yaw;
        walking = !in_cart(avatar->second.mode);
        const auto player = state.online.players.find(carrier);
        hand = player != state.online.players.end() ? player->second.hand : handedness::right;
    }
    const float unit = state.tuning.scale.meters_per_world_unit;
    const float height = standard_height_meters(state.tuning) * golfer_scale_of(state, carrier);
    // The club hand is kept for clubs.
    const glm::vec3 ahead = yaw_direction(yaw);
    const glm::vec3 beside = feet + yaw_left(ahead) * (hand_sign(hand) * figure_hanging_hand.x * height / unit);
    if (!walking) {
        const glm::vec3 foot = beside + world_up * (held_foot_lift_meters / unit);
        return carried_flag{foot, foot + world_up * (length_meters / unit), true};
    }
    const glm::vec3 grip = beside + world_up * ((figure_hanging_hand.y * height - held_grip_below_wrist_meters) / unit);
    const glm::vec3 along = (ahead * std::cos(held_tip_rise) + world_up * std::sin(held_tip_rise)) * (length_meters / unit);
    return carried_flag{grip - along * held_grip_share, grip + along * (1.0f - held_grip_share), false};
}

void handle_flag_here(game_state& state) {
    if (const std::optional<flag_action> action = my_flag_action(state)) {
        send_motion_now(state);
        record_flag_action(state, *action);
    }
}
