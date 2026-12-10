#include "sync_harness.h"

#include "game/course_session.h"
#include "game/mode_dispatch.h"
#include "game/online_play.h"
#include "game/play_area.h"
#include "game/server_errors.h"
#include "physics/vector_math.h"
#include "test_support.h"

#include <algorithm>
#include <utility>

namespace {
constexpr std::uint64_t me = 1;
}

sync_harness::sync_harness() : client(started_game(fixture_hub_course())), observer(client), rider(client) {
    // A flat, empty patch makes the link the only source of uncertainty.
    client.area = play_area{};
    client.world.cart_roads.clear();
    cart = room_cart{glm::vec3(0.0f), 0.0f, 0};
    parking = pose_of(cart);
    client.cart.pose = parking;
    client.player.position = step_out_position(parking, cart_seat::driver, client.tuning.cart);
    avatar = current_motion(client);
    client.play = play_mode::online;
    client.online.status = net_status::connected;
    client.online.account_id = me;
    client.online.room_ready = true;
    observer.play = play_mode::online;
    observer.online.status = net_status::connected;
    observer.online.account_id = 2;
    observer.takes_cart = false;
    observer.area = client.area;
    mover = placed_mover(mover_state{}, avatar.position);
    mover.credit_seconds = client.tuning.server.max_motion_gap_seconds;
    publish();
    run(0.2f);
}

float sync_harness::roll() {
    random = random * 1664525U + 1013904223U;
    return static_cast<float>(random >> 8) / 16777216.0f;
}

void sync_harness::publish() {
    inbound.push_back(current());
}

sync_harness::snapshot sync_harness::current(const std::string& reducer, const std::string& error,
                                             const std::string& rider_error) {
    return snapshot{now + latency + roll() * jitter, ++revision, cart, avatar, reducer, error,
                    rider_avatar, rider_cart, rider_present, rider_error};
}

void sync_harness::send() {
    const std::vector<net_command> commands = std::move(client.net_commands);
    client.net_commands.clear();
    for (net_command command : commands) {
        if (!connected) {
            client.motion_sync.last_sent.reset();
            continue;
        }
        if (command.type == net_command_type::motion) {
            next_id += 0.001;
            command.motion.client_time = next_id;
            motion_sent(client, command, next_id);
            if (drop_next_motion) {
                drop_next_motion = false;
                continue;
            }
        }
        if (roll() >= loss) {
            outbound.push_back(message{now + latency + roll() * jitter, command});
        }
    }
}

void sync_harness::reduce(const net_command& command) {
    std::string error;
    const char* reducer = "";
    std::optional<cart_decision> decision;
    switch (command.type) {
    case net_command_type::motion: {
        reducer = reducer_update_motion;
        if (!refuse_next_motion.empty()) {
            error = std::move(refuse_next_motion);
            refuse_next_motion.clear();
            break;
        }
        const move_request request{command.motion, command.first_step, command.start, command.runs, command.first_time_ms};
        const move_outcome moved = play_move(mover, cart, me, request, static_cast<float>(now - accepted_at), world());
        error = moved.error;
        if (error.empty() && !moved.repeated) {
            mover = moved.mover;
            avatar = moved.shown;
            if (moved.cart) { cart = *moved.cart; }
            accepted_at = now;
            if (after_move) { after_move(moved); }
        }
        break;
    }
    case net_command_type::take_wheel:
        reducer = reducer_take_wheel;
        decision = take_wheel_rule(cart, me, mover.position, client.tuning);
        if (decision->cart) {
            mover.cart_velocity = glm::vec2(0.0f);
            mover.cart_yaw_rate = 0.0f;
            mover.cart_lift_seconds = 0.0f;
            mover.cart_vertical = vertical_body{};
        }
        break;
    case net_command_type::leave_wheel:
        reducer = reducer_leave_wheel;
        decision = leave_wheel_rule(cart, me);
        if (decision->cart) {
            const glm::vec3 out = step_out_position(pose_of(cart), cart_seat::driver, client.tuning.cart);
            mover = placed_mover(mover, glm::vec3(out.x, terrain_height(client.area, out), out.z));
        }
        break;
    case net_command_type::hold_cart:
        reducer = reducer_hold_cart;
        error = hold_cart_error(cart, mover.position, client.tuning);
        break;
    case net_command_type::release_cart:
        reducer = reducer_release_cart;
        break;
    default: return;
    }
    if (decision) {
        error = decision->error;
        if (decision->cart) { cart = *decision->cart; }
    }
    if (!error.empty()) { refusals.push_back(error); }
    inbound.push_back(current(reducer, error));
}

// The room as the server has it: my cart, ball, hand and club, nobody else, and the client's weather.
move_world sync_harness::world() const {
    move_world moving{client.area, client.world.cart_roads, client.tuning};
    moving.walk_speed = client.tuning.player.walk_speed;
    moving.now_ms = static_cast<std::int64_t>(now * 1000.0);
    moving.spec = my_cart_spec(client);
    moving.wetness = client.weather.wetness;
    moving.limits = movement_limits_for(client.tuning, moving.spec, {}, 0);
    moving.own_ball = ball;
    moving.hand = client.hand;
    moving.club = client.selected_club < client.clubs.size() ? &client.clubs[client.selected_club] : nullptr;
    std::vector<cart_pose> carts{pose_of(cart)};
    std::vector<cart_pose> others;
    std::vector<glm::vec3> people;
    if (rider_cart) {
        carts.push_back(pose_of(*rider_cart));
        others.push_back(carts.back());
    }
    if (rider_present && (rider_avatar.mode == motion_mode::walk || rider_avatar.mode == motion_mode::idle)) {
        people.push_back(rider_avatar.position);
    }
    moving.walker_obstacles = walker_obstacles(carts, client.area.cups, flags_in_of(client.flags_out, client.area.cups.size()), client.tuning);
    moving.cart_obstacles = cart_obstacles_of(others, people, client.area.cups, flags_in_of(client.flags_out, client.area.cups.size()), client.tuning);
    return moving;
}

move_world sync_harness::rider_world() const {
    move_world moving{rider.area, rider.world.cart_roads, rider.tuning};
    moving.walk_speed = rider.tuning.player.walk_speed;
    moving.now_ms = static_cast<std::int64_t>(now * 1000.0);
    moving.spec = my_cart_spec(rider);
    moving.limits = movement_limits_for(rider.tuning, moving.spec, {}, 0);
    std::vector<cart_pose> carts{pose_of(cart)};
    if (rider_cart) {
        carts.push_back(pose_of(*rider_cart));
    }
    if (cart.passenger == rider_account) {
        moving.ridden = pose_of(cart);
    }
    moving.walker_obstacles = walker_obstacles(carts, rider.area.cups, flags_in_of(rider.flags_out, rider.area.cups.size()), rider.tuning);
    return moving;
}

void sync_harness::add_rider(const float distance, const std::optional<cart_pose>& own_cart) {
    rider.play = play_mode::online;
    rider.online.status = net_status::connected;
    rider.online.room_ready = true;
    rider.online.account_id = rider_account;
    rider.area = client.area;
    rider.takes_cart = own_cart.has_value();
    if (own_cart) {
        rider.cart.pose = *own_cart;
        rider_cart = room_cart{own_cart->position, own_cart->yaw, 0};
    }
    const cart_tuning& tuning = rider.tuning.cart;
    const glm::vec3 door = step_out_position(parking, cart_seat::passenger, tuning);
    const glm::vec3 outward = seat_side_direction(parking, cart_seat::passenger);
    rider.player.position = door + outward * distance;
    rider.player.yaw = yaw_towards(rider.player.position, seat_position(parking, cart_seat::passenger, tuning));
    rider.player.vertical = vertical_body{rider.player.position.y, 0.0f, true};
    rider_avatar = current_motion(rider);
    rider_mover = placed_mover(mover_state{}, rider_avatar.position);
    rider_mover.credit_seconds = rider.tuning.server.max_motion_gap_seconds;
    rider_present = true;
    publish();
    run(0.3f);
}

void sync_harness::reduce_rider(const net_command& command) {
    std::string error;
    if (command.type == net_command_type::motion) {
        const move_request request{command.motion, command.first_step, command.start, command.runs, command.first_time_ms};
        const move_outcome moved = play_move(rider_mover, rider_cart, rider_account, request,
                                             static_cast<float>(now - rider_accepted_at), rider_world());
        error = moved.error;
        if (error.empty() && !moved.repeated) {
            rider_mover = moved.mover;
            rider_avatar = moved.shown;
            rider_accepted_at = now;
        }
    } else if (command.type == net_command_type::board_cart) {
        if (cart.passenger != 0) {
            error = error_seat_taken;
        } else if (!within_seat_reach(pose_of(cart), cart_seat::passenger, rider_mover.position,
                                      client.tuning)) {
            error = error_too_far;
        } else {
            cart.passenger = rider_account;
        }
    } else {
        return;
    }
    if (!error.empty()) { rider_refusals.push_back(error); }
    inbound.push_back(current({}, {}, error));
}

void sync_harness::tick(const game_input& input, const float dt) {
    now += dt;
    for (auto it = outbound.begin(); it != outbound.end();) {
        if (it->due <= now) {
            const net_command command = it->command;
            it = outbound.erase(it);
            reduce(command);
        } else { ++it; }
    }
    for (auto it = rider_outbound.begin(); it != rider_outbound.end();) {
        if (it->due <= now) {
            const net_command command = it->command;
            it = rider_outbound.erase(it);
            reduce_rider(command);
        } else { ++it; }
    }
    for (auto it = inbound.begin(); it != inbound.end();) {
        if (it->due > now) { ++it; continue; }
        if (connected && it->revision > received) {
            received = it->revision;
            for (game_state* state : {&client, &observer, &rider}) {
                state->online.carts[me] = it->cart;
                room_player player;
                player.motion = it->avatar;
                player.motion_at = static_cast<std::int64_t>(now * 1000000.0);
                state->online.players[me] = player;
                if (it->rider_present) {
                    room_player other;
                    other.motion = it->rider_avatar;
                    other.motion_at = player.motion_at;
                    state->online.players[rider_account] = other;
                    if (it->rider_cart) { state->online.carts[rider_account] = *it->rider_cart; }
                }
            }
        }
        if (connected && !it->rider_error.empty()) {
            rider.online.refusals.push_back({reducer_board_cart, it->rider_error});
        }
        // Refusals are reducer results, never discarded by snapshot coalescing.
        if (connected && !it->error.empty()) {
            client.online.refusals.push_back({it->reducer, it->error});
        }
        it = inbound.erase(it);
    }
    for (game_state* state : {&client, &observer, &rider}) {
        state->online.server_now = static_cast<std::int64_t>(now * 1000000.0);
    }
    update_game(client, input, dt);
    update_game(observer, {}, dt);
    observer.net_commands.clear();
    if (rider_present) {
        update_game(rider, rider_input, dt);
        const std::vector<net_command> commands = std::move(rider.net_commands);
        rider.net_commands.clear();
        for (net_command command : commands) {
            if (command.type == net_command_type::motion) {
                rider_next_id += 0.001;
                command.motion.client_time = rider_next_id;
                motion_sent(rider, command, rider_next_id);
            }
            rider_outbound.push_back(message{now + latency + roll() * jitter, command});
        }
    }
    send();
}

void sync_harness::run(const float seconds, const game_input& input) {
    const int frames = static_cast<int>(seconds / 0.02f) + 1;
    for (int i = 0; i < frames; ++i) { tick(input); }
}

void sync_harness::enter() {
    stand_at_door(client, *shown_cart(client, 0), cart_seat::driver);
    game_input input;
    input.forward_held = true;
    for (int i = 0; i < 60 && on_foot(client); ++i) { tick(input); }
    run(0.8f);
}

void sync_harness::exit() {
    game_input input;
    input.interact = true;
    tick(input);
    run(0.8f);
}

void sync_harness::disconnect() {
    connected = false;
    outbound.clear();
    inbound.clear();
    client.online.carts.clear();
    client.online.players.clear();
    client.online.room_ready = false;
    client.online.status = net_status::connecting;
    reset_motion_sync(client);
    client.net_commands.clear();
}

void sync_harness::reconnect() {
    connected = true;
    client.online.status = net_status::connected;
    client.online.room_ready = true;
    client.ride.reset();
    client.player.position = avatar.position;
    // Joining again starts the room's rows afresh.
    mover = placed_mover(mover_state{}, avatar.position);
    mover.credit_seconds = client.tuning.server.max_motion_gap_seconds;
    publish();
    run(0.5f);
}

bool sync_harness::invariant() const {
    if (!driving_cart(client)) {
        const auto shown = shown_cart(client, 0);
        const auto row = client.online.carts.find(me);
        if (shown && row != client.online.carts.end() &&
            (!near(shown->position, row->second.position, 0.0001f) || !near(shown->yaw, row->second.yaw, 0.0001f))) {
            return false;
        }
    }
    return client.motion_sync.history.empty() || client.motion_sync.clock - client.motion_sync.history.front().sent_at <=
        client.tuning.net.max_unacked_seconds;
}

bool sync_harness::agrees() const {
    const auto mine = shown_cart(client, 0);
    const auto theirs = shown_cart(observer, me);
    return mine && theirs && near(mine->position, cart.position, 0.04f) && near(theirs->position, cart.position, 0.04f) &&
        near(mine->yaw, cart.yaw, 0.02f) && near(theirs->yaw, cart.yaw, 0.02f);
}
