#include "core/online_session.h"

#include "game/text_ids.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

namespace {
constexpr std::int64_t micros_per_minute = 60LL * 1000000LL;
constexpr std::int64_t micros_per_hour = 60LL * micros_per_minute;

// How many units the code still works, rounded up: one with seconds left
// still shows one. 0 for no code, or an expired one.
int code_left(const std::optional<account_code_info>& code, const std::int64_t now_micros, const std::int64_t unit) {
    const std::int64_t left = code ? code->expires_at_micros - now_micros : 0;
    return left > 0 ? static_cast<int>((left + unit - 1) / unit) : 0;
}
}

online_session::online_session(net_client client) : net_(std::move(client)) {}

bool online_session::refresh_catalog(startup_catalog& catalog) {
    if (!installed_courses_) installed_courses_ = catalog.courses;
    if (net_.status() != net_status::connected || !net_.course_catalog_ready()) {
        if (!server_catalog_) return false;
        catalog.courses = *installed_courses_;
        server_catalog_ = false;
        return true;
    }
    if (server_catalog_ && catalog_generation_ == net_.course_catalog_generation()) return false;
    std::vector<startup_course_option> options;
    for (const auto& [id, listing] : net_.course_catalog()) {
        const auto installed = std::find_if(installed_courses_->begin(), installed_courses_->end(), [&](const auto& item) {
            return item.course.id == id && item.course.package_revision == listing.course.package_revision;
        });
        if (installed != installed_courses_->end()) options.push_back(*installed);
        else {
            startup_course_option option;
            option.course = listing.course;
            option.total_par = listing.total_par;
            option.length_meters = listing.length_meters;
            options.push_back(std::move(option));
        }
    }
    catalog.courses = std::move(options);
    catalog_generation_ = net_.course_catalog_generation();
    server_catalog_ = true;
    return true;
}

void online_session::update(game_state& state) {
    refusals_.clear();
    net_.update(state);
    while (std::optional<reducer_failure> failure = net_.take_reducer_failure()) {
        refusals_.push_back(std::move(*failure));
    }
}

bool online_session::knocked_out() const {
    return failure_id(net_.failure()) == net_failure_knocked_out;
}

online_menu_status online_session::menu_status(const game_state& state, const std::chrono::system_clock::time_point now) const {
    online_menu_status status;
    status.available = true;
    status.status = net_.status();
    status.guest = net_.guest();
    // A knockout is no failure of signing in: the player may sign in again at once.
    if (!net_.failure().empty() && !knocked_out()) {
        status.failure_id = failure_id(net_.failure());
    }
    status.account_id = state.online.account_id;
    status.name = state.online.display_name;
    if (state.online.room && state.online.room_ready) {
        status.room_course_id = state.online.room->course_id;
    }
    const std::int64_t now_micros = std::chrono::duration_cast<std::chrono::microseconds>(now.time_since_epoch()).count();
    status.link_code_minutes_left = code_left(net_.link_code(), now_micros, micros_per_minute);
    if (status.link_code_minutes_left > 0) {
        status.link_code = net_.link_code()->code;
    }
    status.support_code_hours_left = code_left(net_.support_code(), now_micros, micros_per_hour);
    if (status.support_code_hours_left > 0) {
        status.support_code = net_.support_code()->code;
    }
    status.link_result = net_.link_result();
    status.link_results = net_.link_results();
    status.reducer_failures = refusals_;
    return status;
}

void online_session::carry_out(const std::vector<online_request>& requests, game_state& state) {
    for (const online_request& request : requests) {
        switch (request.type) {
        case online_request_type::begin_silent_login:
            net_.begin_silent_login();
            break;
        case online_request_type::begin_login:
            net_.begin_login();
            break;
        case online_request_type::cancel_login:
            net_.cancel_login();
            break;
        case online_request_type::sign_out:
            net_.sign_out(state);
            break;
        case online_request_type::claim_name:
            net_.claim_name(request.text);
            break;
        case online_request_type::redeem_link_code:
            net_.redeem_link_code(request.text);
            break;
        case online_request_type::create_link_code:
            net_.create_link_code();
            break;
        case online_request_type::create_support_code:
            net_.create_support_code();
            break;
        case online_request_type::join_course:
            net_.join_course(request.text);
            break;
        case online_request_type::leave_room:
            net_.leave_room();
            break;
        }
    }
}

online_round_status online_session::watch_round(const game_state& state) {
    const net_status status = net_.status();
    if (status == net_status::signed_out || status == net_status::failed) {
        rejoining_ = false;
        return {online_round_event::lost, status == net_status::failed && knocked_out() ? text_menu_knocked_out : std::string()};
    }
    if (status != net_status::connected) {
        // Signing in again by itself: the room is gone once it is back.
        rejoining_ = true;
        rejoin_sent_ = false;
        return {};
    }

    const std::optional<online_room>& room = state.online.room;
    const std::string target = rejoining_ ? online_hub_course :
        (!state.hub_flow.travel_course.empty() ? state.hub_flow.travel_course : state.place.id);
    const bool in_course_room = room && room->course_id == target;
    if (!rejoining_ && !state.hub_flow.travel_course.empty()) {
        return in_course_room && state.online.room_ready ? online_round_status{online_round_event::restart, {}} : online_round_status{};
    }
    if (!rejoining_) {
        if (in_course_room) {
            return {};
        }
        if (room && room->course_id == online_hub_course && state.kind == place_kind::course && state.online.room_ready) {
            return {online_round_event::restart, {}}; // explicit server maintenance
        }
        // Taken out of the room while connected: this account signed in
        // somewhere else, which ends the room state here.
        return {online_round_event::lost, text_online_room_lost};
    }
    const bool refused = std::any_of(refusals_.begin(), refusals_.end(),
                                     [](const reducer_failure& failure) { return failure.reducer == "join_course"; });
    if (refused) {
        rejoining_ = false;
        return {online_round_event::lost, text_online_room_lost};
    }
    if (in_course_room && state.online.room_ready && rejoin_sent_) {
        rejoining_ = false;
        return {online_round_event::restart, {}};
    }
    if (!rejoin_sent_ && state.online.account_id != 0) {
        net_.join_course(online_hub_course);
        rejoin_sent_ = true;
    }
    return {};
}

void online_session::leave_round() {
    rejoining_ = false;
    net_.leave_room();
}
