#include "game/shared_radio.h"

#include "game/game_state.h"
#include "game/mode_dispatch.h"

#include <algorithm>
namespace {
bool sharing(const game_state& state) {
    return is_online(state) && state.online.status == net_status::connected && state.online.room_ready &&
        state.online.room && state.online.account_id != 0;
}

std::int64_t server_now_ms(const game_state& state) {
    return state.online.server_now / 1000;
}

const radio_session* radio_in(const game_state& state, const std::uint64_t cart) {
    const auto found = state.online.radios.find(cart);
    return found != state.online.radios.end() ? &found->second : nullptr;
}

const radio_session* controlled_by_me(const game_state& state) {
    for (const auto& [cart, session] : state.online.radios) {
        if (session.controller == state.online.account_id) { return &session; }
    }
    return nullptr;
}

const radio_session* listened_to(const game_state& state) {
    const auto me = state.online.radio_listeners.find(state.online.account_id);
    return me != state.online.radio_listeners.end() ? radio_in(state, me->second.cart_owner) : nullptr;
}

void push(game_state& state, const net_command_type type, const std::uint64_t cart, const radio_session& radio = {}) {
    net_command command;
    command.type = type;
    command.room_id = state.online.room->room_id;
    command.cart_owner = cart;
    command.radio = radio;
    state.net_commands.push_back(command);
}

// My radio as a shared one now: its song while on the air, from the server's clock now.
radio_session playing_now(const game_state& state, const my_radio& mine, const std::uint64_t cart, const std::uint64_t revision) {
    radio_session now;
    now.cart_owner = cart;
    now.controller = state.online.account_id;
    now.track = mine.on_air ? mine.track : std::string{};
    now.playing = mine.on_air;
    now.position_ms = mine.on_air ? static_cast<std::int64_t>(mine.position_seconds * 1000.0f) : 0;
    now.anchored_at_ms = server_now_ms(state);
    now.revision = revision;
    return now;
}
}

radio_steer update_shared_radio(game_state& state, const my_radio& mine, const float dt) {
    shared_radio_sync& sync = state.radio_share;
    if (!sharing(state)) {
        sync = shared_radio_sync{};
        return {};
    }
    const std::uint64_t me = state.online.account_id;
    sync.quiet_seconds = std::max(0.0f, sync.quiet_seconds - dt);
    const bool quiet = sync.quiet_seconds > 0.0f;
    if (sync.pending) {
        const radio_session* asked = radio_in(state, *sync.pending);
        sync.pending_seconds += dt;
        if ((asked != nullptr && asked->controller == me) || sync.pending_seconds > state.tuning.net.max_unacked_seconds) {
            sync.pending.reset();
        }
    }
    if (sync.leaving && radio_in(state, *sync.leaving) == nullptr) { sync.leaving.reset(); }

    const radio_session* listening = sync.pending ? nullptr : listened_to(state);
    if (listening != nullptr) {
        sync.sent.reset();
        const bool has = !listening->track.empty() && mine.has_followed_track;
        const std::pair<std::string, bool> availability{listening->track, has};
        if (!quiet && sync.reported != availability) {
            radio_session told;
            told.track = has ? listening->track : std::string{};
            push(state, net_command_type::listen_cart_radio, listening->cart_owner, told);
            sync.reported = availability;
        }
        radio_steer steer;
        steer.follow = listening->track;
        if (listening->playing) {
            steer.follow_seconds = static_cast<float>(radio_position_at(*listening, server_now_ms(state))) / 1000.0f;
        }
        steer.cart = listening->cart_owner;
        return steer;
    }
    sync.reported.reset();

    const radio_session* controlled = controlled_by_me(state);
    if (controlled != nullptr && controlled->cart_owner != sync.leaving) {
        if (mine.cart != controlled->cart_owner) {
            // My radio went to another cart: this one is off for everyone.
            sync.leaving = controlled->cart_owner;
            sync.sent.reset();
            push(state, net_command_type::leave_cart_radio, controlled->cart_owner);
            return {};
        }
        const radio_session now = playing_now(state, mine, controlled->cart_owner, controlled->revision);
        sync.since_sent += dt;
        if (!quiet && radio_send_due(sync.sent, now, sync.since_sent, state.tuning.net)) {
            push(state, net_command_type::set_cart_radio, now.cart_owner, now);
            sync.sent = now;
            sync.since_sent = 0.0f;
        }
        return {};
    }
    sync.sent.reset();

    // My own radio playing in the cart I sit in, with no shared radio: it
    // becomes one. Out of the cart, it stays mine alone.
    const std::optional<std::uint64_t> seat = state.ride
        ? std::optional<std::uint64_t>(state.ride->owner == 0 ? me : state.ride->owner) : std::nullopt;
    if (!quiet && !sync.pending && mine.playing && mine.cart && mine.cart == seat && sync.declined != mine.cart &&
        radio_in(state, *mine.cart) == nullptr) {
        push(state, net_command_type::set_cart_radio, *mine.cart, playing_now(state, mine, *mine.cart, 0));
        sync.pending = *mine.cart;
        sync.pending_seconds = 0.0f;
    }
    return {};
}

shared_press press_shared_radio(game_state& state, const std::uint64_t cart, const bool skip) {
    shared_radio_sync& sync = state.radio_share;
    if (!sharing(state)) { return shared_press::mine; }
    if (sync.declined == cart) { sync.declined.reset(); }
    sync.quiet_seconds = 0.0f;
    const radio_session* session = radio_in(state, cart);
    if (session == nullptr || session->controller == state.online.account_id) { return shared_press::mine; }
    if (!skip) {
        const radio_session* listening = listened_to(state);
        if (listening != nullptr && listening->cart_owner == cart) {
            push(state, net_command_type::leave_cart_radio, cart);
        } else {
            push(state, net_command_type::listen_cart_radio, cart);
            sync.reported = std::make_pair(session->track, false);
        }
        return shared_press::listening;
    }
    radio_session taken;
    taken.anchored_at_ms = server_now_ms(state);
    taken.revision = session->revision;
    push(state, net_command_type::set_cart_radio, cart, taken);
    sync.pending = cart;
    sync.pending_seconds = 0.0f;
    sync.sent.reset();
    return shared_press::taking_over;
}

void leave_shared_radio(game_state& state) {
    if (!sharing(state)) { return; }
    if (const radio_session* controlled = controlled_by_me(state)) {
        push(state, net_command_type::leave_cart_radio, controlled->cart_owner);
        state.radio_share.leaving = controlled->cart_owner;
    }
    if (const radio_session* listening = listened_to(state)) {
        push(state, net_command_type::leave_cart_radio, listening->cart_owner);
    }
}

void radio_refused(game_state& state) {
    shared_radio_sync& sync = state.radio_share;
    if (sync.pending) { sync.declined = sync.pending; }
    sync.pending.reset();
    sync.sent.reset();
    sync.reported.reset();
    sync.quiet_seconds = state.tuning.net.radio_update_seconds;
}
