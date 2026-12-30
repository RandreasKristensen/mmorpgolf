#include "cart_rules.h"

#include "game/cart_toppling.h"
#include "game/server_errors.h"

#include <cmath>

namespace {
cart_decision accepted(const room_cart& cart) { return {cart, {}}; }
cart_decision refused(const char* error) { return {std::nullopt, error}; }
}

cart_decision take_wheel_rule(const room_cart& cart, const std::uint64_t account, const glm::vec3& player,
                              const game_tuning& tuning) {
    if (cart.driver != 0) { return refused(error_seat_taken); }
    if (cart.condition != cart_condition::upright) { return refused(error_cart_overturned); }
    if (!within_seat_reach(pose_of(cart), cart_seat::driver, player, tuning)) {
        return refused(error_too_far);
    }
    room_cart seated = cart;
    seated.driver = account;
    return accepted(seated);
}

cart_decision leave_wheel_rule(const room_cart& cart, const std::uint64_t account) {
    if (cart.driver != account || account == 0) { return refused(error_not_in_cart); }
    room_cart parked = cart;
    parked.driver = 0;
    return accepted(parked);
}

std::string hold_cart_error(const room_cart& cart, const glm::vec3& player, const game_tuning& tuning) {
    if (!cart_tipped(cart.condition)) { return error_cart_upright; }
    if (!within_interact_reach(player, nearest_footprint_point(pose_of(cart), player, tuning.cart), tuning.cart.board_reach,
                               tuning.server)) {
        return error_too_far;
    }
    if (!at_roof_side(pose_of(cart), player, tuning.cart)) {
        return error_cart_roof_side;
    }
    return {};
}

cart_decision right_cart_rule(const room_cart& cart, const game_tuning& tuning, const play_area& area,
                              const std::vector<solid>& others) {
    if (!cart_tipped(cart.condition)) { return refused(error_cart_upright); }
    const cart_pose lying = pose_of(cart);
    const cart_pose upright = righted_pose(lying, area, others, tuning);
    room_cart righted = cart;
    righted.condition = cart_condition::upright;
    righted.position = upright.position;
    righted.yaw = upright.yaw;
    righted.lying = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    righted.toppling = cart_toppling{};
    return accepted(righted);
}

cart_decision tow_cart_rule(const room_cart& cart, const cart_pose& parking) {
    if (cart.condition != cart_condition::sunk) { return accepted(cart); }
    room_cart towed = cart;
    towed.position = parking.position;
    towed.yaw = parking.yaw;
    towed.condition = cart_condition::upright;
    towed.driver = 0;
    towed.passenger = 0;
    towed.behind_driver = 0;
    towed.behind_passenger = 0;
    return accepted(towed);
}

cart_decision settle_cart_rule(const room_cart& cart, const std::int64_t now_ms, const cart_spec& spec,
                               const game_tuning& tuning, const play_area& area, const std::vector<solid>& others) {
    const toppling_world world{area, tuning, spec};
    if (!cart_tipped(cart.condition) || !cart_on_wheels(pose_of(cart), world)) {
        return accepted(cart);
    }
    const cart_rest rest = toppling_rest(cart.toppling.start, world);
    const std::int64_t duration = static_cast<std::int64_t>(std::ceil(static_cast<double>(rest.seconds) * 1000.0));
    return now_ms - cart.toppling.began_ms >= duration ? right_cart_rule(cart, tuning, area, others) : accepted(cart);
}
