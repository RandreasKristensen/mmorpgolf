#pragma once

// A client, an observer and optionally a second client (the rider, who walks
// into my passenger door) against the reducer's real movement and cart
// rules, over a deterministic faulty link. Snapshots carry a revision, as
// ordered SDK transactions do; outbound inputs may be lost, delayed or
// reordered.

#include "game/game_state.h"
#include "cart_rules.h"
#include "movement_rules.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

struct sync_harness {
    game_state client;
    game_state observer;
    game_state rider;  // account rider_account, once add_rider has put him in the room
    game_input rider_input;
    room_cart cart;
    net_motion avatar;  // my avatar row
    mover_state mover;  // my motion_state row
    net_motion rider_avatar;          // his avatar row
    mover_state rider_mover;          // his motion_state row
    std::optional<room_cart> rider_cart;  // his own cart's row
    bool rider_present = false;
    std::vector<std::string> rider_refusals;
    std::optional<glm::vec3> ball;  // my ball row, at rest
    cart_pose parking;
    double now = 1.0;
    double accepted_at = 1.0;
    double next_id = 1.0;
    float latency = 0.04f;
    float jitter = 0.0f;
    float loss = 0.0f;
    bool connected = true;
    bool drop_next_motion = false;
    std::string refuse_next_motion;
    std::uint32_t random = 37;
    std::vector<std::string> refusals;
    // Called with each motion the server accepts and plays, as the reducer hands its steps to the flights.
    std::function<void(const move_outcome&)> after_move;

    sync_harness();
    void tick(const game_input& input = {}, float dt = 0.02f);
    void run(float seconds, const game_input& input = {});
    // Puts him `distance` outside my passenger door facing it, with his own
    // cart parked at `own_cart` when given.
    void add_rider(float distance, const std::optional<cart_pose>& own_cart = std::nullopt);
    void enter();
    void exit();
    void disconnect();
    void reconnect();
    void publish();
    bool invariant() const;
    bool agrees() const;
    // The room as the server has it, for its movement rules.
    move_world world() const;
    // The room as the server has it for his movement rules.
    move_world rider_world() const;
    static constexpr std::uint64_t rider_account = 3;

private:
    struct message {
        double due = 0.0;
        net_command command;
    };
    struct snapshot {
        double due = 0.0;
        std::uint64_t revision = 0;
        room_cart cart;
        net_motion avatar;
        std::string reducer;
        std::string error;
        net_motion rider_avatar;
        std::optional<room_cart> rider_cart;
        bool rider_present = false;
        std::string rider_error;
    };
    std::vector<message> outbound;
    std::vector<message> rider_outbound;
    double rider_accepted_at = 1.0;
    double rider_next_id = 1.0;
    std::vector<snapshot> inbound;
    std::uint64_t revision = 0;
    std::uint64_t received = 0;
    float roll();
    void send();
    void reduce(const net_command& command);
    void reduce_rider(const net_command& command);
    snapshot current(const std::string& reducer = {}, const std::string& error = {}, const std::string& rider_error = {});
};
