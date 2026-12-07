// Server-clock bag/item/watch rows, including a real late room subscription.
#include "check_runtime.h"
#include "game/carried_clubs.h"
#include "game/golf_bag.h"
#include "game/mode_dispatch.h"
#include "game/remote_players.h"

#include <algorithm>
#include <cmath>

namespace {
bool leave_observer(live_check& run) {
    const auto account = run.state(5).online.account_id;
    run[5].client.sign_out(run.state(5));
    return run.require("observer disconnects before the next action", run.until([&] {
        return !run.state(5).online.room && !run.state(0).online.players.count(account);
    }));
}

bool join_observer(live_check& run) {
    run[5].client.begin_login();
    if (!run.require("late observer completes a fresh guest handshake", run.until([&] {
        return run.state(5).online.status == net_status::connected && run.state(5).online.account_id != 0;
    }))) { return false; }
    run[5].client.claim_name("CHECK" + std::to_string(run.state(5).online.account_id));
    if (!run.until([&] { return !run.state(5).online.display_name.empty(); })) { return false; }
    run[5].client.join_course(online_hub_course);
    return run.require("late observer adopts a complete hub snapshot", run.until([&] {
        const auto& s = run.state(5);
        return s.online.room_ready && run[5].adopted_room && s.remote_avatars.count(run.state(0).online.account_id);
    }));
}

bool resumed_handling(live_check& run, const room_bag& row) {
    const auto account = run.state(0).online.account_id;
    const auto& observer = run.state(5);
    const auto bag = observer.online.bags.find(account);
    const auto avatar = observer.remote_avatars.find(account);
    if (!run.require("late snapshot keeps the authoritative bag start and carried membership",
        bag != observer.online.bags.end() && bag->second.handled_at == row.handled_at &&
        bag->second.carried_clubs == row.carried_clubs && bag->second.club_in_hand == row.club_in_hand)) { return false; }
    if (!run.require("late observer resumes active handling part way", avatar != observer.remote_avatars.end() &&
        avatar->second.handling && avatar->second.handling->elapsed > 0.0f)) { return false; }
    const float since = server_seconds_between(row.handled_at, observer.online.server_now);
    return run.require("handling pose uses the server clock instead of restarting at receipt",
        std::abs(avatar->second.handling->elapsed - since) < 0.15f);
}
}

bool check_hud(live_check& run) {
    for (std::size_t i = 0; i < 6; ++i) { run[i].client.join_course(online_hub_course); }
    if (!run.require("six complete hub snapshots for HUD checks", run.until([&] {
        for (std::size_t i = 0; i < 6; ++i) {
            const auto& s = run.state(i);
            if (!s.online.room_ready || !run[i].adopted_room || !s.online.bags.count(s.online.account_id) ||
                s.online.server_now == 0) { return false; }
        }
        return true;
    }))) { return false; }
    auto& actor = run.state(0);
    const auto account = actor.online.account_id;
    if (!leave_observer(run)) { return false; }
    run[0].input.move_bag = true;
    run[0].input.watch_held = true;
    run.tick();
    run[0].input.move_bag = false;
    if (!run.require("bag move has one authoritative handling start", run.until([&] {
        const auto& row = actor.online.bags.at(account);
        return row.place.where != bag_where::on_back && row.handling && row.handled_at > 0;
    }))) { return false; }
    const room_bag moved = actor.online.bags.at(account);
    net_command smoke;
    smoke.type = net_command_type::use_item;
    smoke.item_id = actor.default_loadout.smokable;
    run.send(0, smoke);
    if (!run.require("item use persists with a server start", run.until([&] {
        const auto& rows = run.state(1).online.item_uses;
        return std::any_of(rows.begin(), rows.end(), [&](const auto& entry) {
            return entry.second.account_id == account && entry.second.used_at > 0;
        });
    }))) { return false; }
    if (!join_observer(run) || !resumed_handling(run, moved)) { return false; }
    const auto& observer = run.state(5);
    const auto& shown = observer.remote_avatars.at(account);
    if (!run.require("late item snapshot resumes silently", shown.smoking && shown.smoking->elapsed > 0.0f &&
        std::none_of(observer.audio_events.begin(), observer.audio_events.end(), [](const auto& event) {
            return event.type == audio_event_type::item_use;
        }))) { return false; }
    if (!run.require("watch is held on the same authoritative start for owner and observer", run.until([&] {
        const auto own = actor.online.players.find(account);
        const auto other = observer.online.players.find(account);
        return own != actor.online.players.end() && other != observer.online.players.end() && own->second.motion &&
            other->second.motion && own->second.motion->watch.held && other->second.motion->watch.held &&
            own->second.motion->watch.changed_at == other->second.motion->watch.changed_at;
    }))) { return false; }
    run[0].input = {};
    run.wait(actor.tuning.player.bag_handle_seconds);
    if (!leave_observer(run)) { return false; }
    const std::string before = actor.online.bags.at(account).club_in_hand;
    const auto next = std::find_if(actor.clubs.begin(), actor.clubs.end(), [&](const auto& club) { return club.id != before; });
    if (!run.require("a different club can be taken from the bag", next != actor.clubs.end() && take_bag_club(actor, next->id, 0))) { return false; }
    if (!run.require("club replacement is acknowledged with its exact outgoing and incoming clubs", run.until([&] {
        const auto& row = actor.online.bags.at(account);
        return row.club_in_hand == next->id && row.handling && row.handling->club_out == before &&
            row.handling->club_in == next->id && row.handled_at > moved.handled_at && !actor.bag_expected;
    }))) { return false; }
    const room_bag taken = actor.online.bags.at(account);
    if (!join_observer(run) || !resumed_handling(run, taken)) { return false; }
    for (std::size_t i = 0; i < 6; ++i) {
        if (!run.require("HUD flow has no unexpected refusal or prediction breach",
            run[i].failures.empty() && run.state(i).motion_sync.breaches == 0)) { return false; }
    }
    return true;
}
