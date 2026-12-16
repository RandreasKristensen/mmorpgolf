#pragma once

// Booked-revision acquisition owned by net_client. Payloads stay out of room
// snapshots; only a completely verified installed package can be admitted.
#include "game/course_definition.h"
#include "net/stdb_bridge.h"
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct online_course_listing {
    course_definition course;
    std::uint32_t world_id = 0;
    int total_par = 0;
    int length_meters = 0;
};

class course_transfer {
public:
    void configure(std::string asset_root, std::filesystem::path cache_root);
    void reset(stdb_client* client);
    bool handle(stdb_client* client, const stdb_event& event);
    void update(stdb_client* client);
    const course_definition* prepared(std::uint32_t world_id) const;
    bool admitted(std::uint32_t world_id) const;
    bool configured() const { return !asset_root_.empty(); }
    const std::map<std::string, online_course_listing>& catalog() const { return catalog_; }
    std::uint64_t catalog_generation() const { return catalog_generation_; }
    const std::string& error() const { return error_; }
private:
    void cancel_payload(stdb_client* client);
    void forget_package(stdb_client* client);
    void fail(stdb_client* client, const std::string& reason);
    void prepare(stdb_client* client);
    void install(stdb_client* client);
    void request(stdb_client* client);
    std::string asset_root_;
    std::filesystem::path cache_root_;
    std::optional<course_definition> course_;
    std::uint32_t world_id_ = 0;
    std::uint32_t size_ = 0;
    std::uint32_t payload_subscription_ = 0;
    std::uint32_t first_ = 0;
    std::uint32_t count_ = 0;
    std::vector<bool> received_;
    bool pending_ = false;
    bool ready_ = false;
    bool confirmation_sent_ = false;
    bool confirmed_ = false;
    std::string error_;
    std::optional<std::chrono::steady_clock::time_point> deadline_;
    std::optional<std::string> dependency_;
    std::map<std::string, online_course_listing> catalog_;
    std::uint64_t catalog_generation_ = 0;
};
