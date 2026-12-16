#include "check_runtime.h"
#include "game/address_view.h"
#include "game/golf_bag.h"
#include "game/green_flags.h"
#include "game/my_balls.h"
#include "game/mode_dispatch.h"
#include "game/movement_step.h"
#include "game/remote_players.h"
#include "game/sent_setup.h"
#include "game/shot_setup.h"
#include "game/server_errors.h"
#include "physics/vector_math.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace {
// A malformed client's motion claim, sent through the real SDK as one: the
// harness numbers its steps after the game's own. Returns its motion id.
double claim(live_check& run, const motion_mode mode, const glm::vec3 position, const std::vector<move_run>& runs = {},
             const glm::vec3 start = glm::vec3(0.0f), const sent_setup setup = {}) {
    auto& s = run.state(0);
    send_motion_now(s); run.tick();
    net_command c; c.type = net_command_type::motion;
    c.motion.mode = mode; c.motion.position = position; c.motion.yaw = s.player.yaw; c.motion.setup = setup;
    c.first_step = s.motion_sync.step + 1; c.start = start; c.runs = runs;
    for (const auto& r : runs) { s.motion_sync.step += r.steps; }
    run.send(0, c); run.tick();
    return s.motion_sync.last_sent ? s.motion_sync.last_sent->client_time : 0.0;
}
bool accepted(live_check& run, const double id) {
    const auto& s = run.state(0);
    return run.until([&] { const auto me = my_room_player(s); return id != 0.0 && me && me->motion && me->motion->client_time >= id; });
}
glm::vec3 row(live_check& run) { return my_room_player(run.state(0))->motion->position; }
bool unmoved(live_check& run, const char* label, const glm::vec3 before) {
    run.wait(0.5f);
    const auto after = row(run);
    std::printf("  row before (%.3f,%.3f,%.3f) after (%.3f,%.3f,%.3f)\n", before.x, before.y, before.z, after.x, after.y, after.z);
    return run.require(label, glm::length(after - before) < 0.05f);
}

// A1: positions come from the server's own state, never the claim.
bool check_claims(live_check& run) {
    auto& s = run.state(0);
    const auto idle_step = std::vector<move_run>{move_run{move_input{move_kind::walk, 0, 0, false, false, quantise_yaw(s.player.yaw)}, 1}};
    for (const float dy : {500.0f, -500.0f}) {
        const auto before = row(run);
        const auto id = claim(run, motion_mode::idle, s.player.position, idle_step, before + glm::vec3(0, dy, 0));
        if (!run.require("idle step claiming a start far above/below is played", accepted(run, id)) ||
            !unmoved(run, "idle step at the same XZ keeps the server's height", before)) { return false; }
    }
    auto before = row(run);
    claim(run, motion_mode::ride, s.player.position + glm::vec3(1, 0, 0));
    if (!run.refusal(0, reducer_update_motion, error_not_in_cart) || !unmoved(run, "unseated ride claim leaves the body", before)) { return false; }

    net_command drop; drop.type = net_command_type::place_practice_ball; drop.placed = s.player.position; run.send(0, drop);
    if (!run.require("own ball for address claims", run.until([&] { return s.online.balls.count(s.online.account_id) != 0; }))) { return false; }
    const auto ball = s.online.balls.at(s.online.account_id).position;
    sent_setup setup; setup.aim = quantise_yaw(s.player.yaw);
    const auto bag = s.online.bags.at(s.online.account_id);
    const auto club = std::find_if(s.clubs.begin(), s.clubs.end(), [&](const auto& c) { return c.id == bag.club_in_hand; });
    if (!run.require("a club in hand for address claims", club != s.clubs.end())) { return false; }
    setup = clamped_sent_setup(setup, *club, s.tuning.setup);
    shot_setup stood; stood.ball_start = ball; stood.hand = my_room_player(s)->hand;
    const auto stance = stance_at_address(s.area, with_sent_setup(stood, setup), club->spec, 1.0f, s.tuning).position;
    const auto offset = s.player.position + glm::vec3(2.5f, 0, 0);
    const auto id = claim(run, motion_mode::address, offset, {}, glm::vec3(0.0f), setup);
    if (!run.require("address beside own ball accepted", accepted(run, id))) { return false; }
    std::printf("  address claim (%.2f,%.2f,%.2f) stance (%.2f,%.2f,%.2f) row (%.2f,%.2f,%.2f)\n", offset.x, offset.y, offset.z,
                stance.x, stance.y, stance.z, row(run).x, row(run).y, row(run).z);
    if (!run.require("address stands the server at its own stance, not the claim",
                     my_room_player(s)->motion->mode == motion_mode::address && glm::length(row(run) - stance) < 0.05f)) { return false; }

    // Out of the ball's reach (interaction radius plus slack), through accepted steps.
    const auto reach = s.tuning.player.ball_interact_radius + s.tuning.server.interact_slack;
    const auto away = ball + safe_normalize(horizontal(s.area.bus->position - ball), glm::vec3(1, 0, 0)) * (reach + 1.5f);
    if (!run.walk(0, away) || !run.require("precondition: out of the ball's reach", horizontal_distance(row(run), ball) > reach + 0.5f)) { return false; }
    before = row(run);
    claim(run, motion_mode::address, ball);
    if (!run.refusal(0, reducer_update_motion, error_too_far) || !unmoved(run, "out-of-reach address claim leaves the body", before)) { return false; }
    if (!run.walk(0, ball)) { return false; }
    run.action(0, net_command_type::pick_up_ball);
    if (!run.require("ball picked up for no-ball claim", run.until([&] { return !s.online.balls.count(s.online.account_id); }))) { return false; }
    before = row(run);
    claim(run, motion_mode::address, before + glm::vec3(1, 0, 0));
    return run.refusal(0, reducer_update_motion, error_too_far) && unmoved(run, "no-ball address claim leaves the body", before);
}

// A drop while my ball still moves keeps it: a spare naming that shot, which
// its flight, with any golfer it meets on the way, brings to rest.
bool check_moving_drop(live_check& run) {
    auto& s = run.state(0);
    const std::uint64_t me = s.online.account_id;
    net_command drop; drop.type = net_command_type::place_practice_ball; drop.placed = s.player.position; run.send(0, drop);
    if (!run.require("a fresh ball to strike", run.until([&] {
        const auto found = s.online.balls.find(me);
        return found != s.online.balls.end() && found->second.stroke_count == 0 && !found->second.in_cup;
    }))) { return false; }
    const room_ball ball = s.online.balls.at(me);
    move_bag(s);
    if (!run.require("bag set down to strike", run.until([&] {
        return !s.handling && s.online.bags.at(me).place.where == bag_where::on_ground;
    }))) { return false; }
    const auto& bag = s.online.bags.at(me);
    const auto club = std::find_if(s.clubs.begin(), s.clubs.end(), [&](const auto& c) { return c.id == bag.club_in_hand; });
    if (!run.require("a club in hand to strike with", club != s.clubs.end())) { return false; }
    // Away from the other checkers, who stand together: none is knocked out for later checks.
    glm::vec3 others(0.0f);
    int counted = 0;
    for (const auto& [id, player] : s.online.players) {
        if (id != me && player.motion) { others += player.motion->position; ++counted; }
    }
    const float aim = counted > 0 ? yaw_towards(others / static_cast<float>(counted), ball.position) : s.player.yaw;
    net_command c; c.type = net_command_type::take_shot; c.stroke = 1;
    c.shot = stock_setup(*club, lie_at(s.area, ball.position), ball.position, aim, handedness::right, 0, s.tuning.setup);
    c.shot.backswing = 0.8f; c.shot.shot_at = shot_unix_ms(s);
    c.flags_out = holes_out(s.online.flags_out);
    const std::size_t count = run[0].shots.size();
    run.send(0, c);
    if (!run.require("the practice shot is accepted", run.until([&] {
        return std::any_of(run[0].shots.begin() + static_cast<std::ptrdiff_t>(count), run[0].shots.end(),
                           [&](const room_shot& shot) { return shot.account_id == me; });
    }))) { return false; }
    const room_shot shot = *std::find_if(run[0].shots.rbegin(), run[0].shots.rend(), [&](const room_shot& each) { return each.account_id == me; });
    const float duration = room_shot_result(s, shot).duration;
    if (!run.require("the shot moves long enough to drop during it", duration > 1.0f)) { return false; }
    drop.placed = s.player.position; run.send(0, drop);
    const auto finishing = [&]() -> const spare_ball* {
        for (const auto& [id, spare] : s.online.spare_balls) {
            if (spare.account == me && spare.shot_at == shot.record.setup.shot_at) { return &spare; }
        }
        return nullptr;
    };
    if (!run.require("the moving ball is a spare naming its shot, a new ball in play", run.until([&] {
        const auto found = s.online.balls.find(me);
        return finishing() != nullptr && found != s.online.balls.end() && found->second.stroke_count == 0 &&
            found->second.last_shot_at == 0;
    }))) { return false; }
    run.wait(duration + s.tuning.server.contact_rewind_seconds + 1.0f);
    std::vector<room_contact> met;
    for (const room_contact& contact : run[0].contacts) {
        if (contact.account_id == me && contact.shot_at == shot.record.setup.shot_at) { met.push_back(contact); }
    }
    std::sort(met.begin(), met.end(), [](const room_contact& a, const room_contact& b) { return a.index < b.index; });
    std::vector<flight_contact> flown;
    for (const room_contact& contact : met) { flown.push_back(contact.contact); }
    const glm::vec3 rest = room_shot_result(s, shot, flown).rest_position;
    const spare_ball* landed = finishing();
    if (landed != nullptr) {
        std::printf("  %zu contacts; replayed rest (%.3f,%.3f,%.3f) spare (%.3f,%.3f,%.3f)\n", flown.size(), rest.x, rest.y, rest.z,
                    landed->position.x, landed->position.y, landed->position.z);
    }
    if (!run.require("its flight lands it as a spare where the shot and its contacts end",
                     landed != nullptr && glm::length(landed->position - rest) < 0.01f)) { return false; }
    move_bag(s);
    return run.require("bag back on to carry on", run.until([&] {
        return !s.handling && s.online.bags.at(me).place.where == bag_where::on_back;
    }));
}
}

bool check_practice(live_check& run) {
    auto& state = run.state(0);
    const auto progress = save_data_to_json(state.online.progress);
    net_command drop; drop.type = net_command_type::place_practice_ball; drop.placed = state.player.position;
    run.send(0, drop);
    if (!run.require("practice drop adopts a hole-free authoritative ball", run.until([&] {
        const auto found = state.online.balls.find(state.online.account_id);
        return found != state.online.balls.end() && found->second.kind == ball_kind::practice && found->second.hole == -1;
    }))) { return false; }
    // The hub drop is never refused (gameplay rules): it replaces the last ball,
    // in reach of the request, else at the accepted feet.
    const auto ball_near = [&](const glm::vec3 at) {
        const auto found = state.online.balls.find(state.online.account_id);
        return found != state.online.balls.end() && found->second.kind == ball_kind::practice && horizontal_distance(found->second.position, at) < 0.05f;
    };
    drop.placed += glm::vec3(1, 0, 0); run.send(0, drop);
    if (!run.require("second drop replaces the ball at the requested point in reach", run.until([&] { return ball_near(drop.placed); }))) { return false; }
    // The ball it replaced lies on as my spare; every ball out is one array of the hub's balls_out.
    const auto spares = [&] {
        std::vector<spare_ball> mine;
        for (const auto& [id, spare] : state.online.spare_balls) { if (spare.account == state.online.account_id) { mine.push_back(spare); } }
        return mine;
    };
    if (!run.require("the replaced ball lies on as one spare", run.until([&] { return spares().size() == 1; }))) { return false; }
    const int cap = state.place.rules.balls_out;
    const auto here = my_room_player(state)->motion->position;
    for (int i = 0; i < cap + 2; ++i) {
        drop.placed = here + glm::vec3(0.2f * static_cast<float>(i % 5), 0, 0.2f * static_cast<float>(i / 5));
        run.send(0, drop); run.tick();
    }
    if (!run.require("drops fill the array: spares plus the ball in play are the cap", run.until([&] {
        return static_cast<int>(spares().size()) == cap - 1;
    }))) { return false; }
    run.wait(0.5f);
    if (!run.require("the cap holds, the oldest having gone", static_cast<int>(spares().size()) == cap - 1)) { return false; }
    // A swap is one transaction: the spare becomes the ball in play, the ball played a spare.
    const spare_ball chosen = spares().front();
    const glm::vec3 played = state.online.balls.at(state.online.account_id).position;
    net_command swap; swap.type = net_command_type::play_ball; swap.ball_id = chosen.id;
    run.send(0, swap);
    if (!run.require("play_ball swaps the spare into play and the ball in play out", run.until([&] {
        const auto ball = state.online.balls.find(state.online.account_id);
        const bool played_out = std::any_of(state.online.spare_balls.begin(), state.online.spare_balls.end(), [&](const auto& entry) {
            return entry.second.account == state.online.account_id && horizontal_distance(entry.second.position, played) < 0.05f; });
        return ball != state.online.balls.end() && horizontal_distance(ball->second.position, chosen.position) < 0.05f &&
            state.online.spare_balls.count(chosen.id) == 0 && played_out && static_cast<int>(spares().size()) == cap - 1;
    }))) { return false; }
    // Lifting one by one: each spare in reach goes, the ball in play stays.
    std::size_t lifted = 0;
    for (const spare_ball& spare : spares()) {
        if (horizontal_distance(spare.position, here) > state.tuning.player.ball_interact_radius) { continue; }
        net_command lift; lift.type = net_command_type::pick_up_ball; lift.ball_id = spare.id;
        run.send(0, lift);
        if (!run.require("pick_up_ball removes just that spare", run.until([&] { return state.online.spare_balls.count(spare.id) == 0; }))) { return false; }
        ++lifted;
    }
    if (!run.require("spares in reach were lifted and the ball in play stayed",
            lifted > 0 && state.online.balls.count(state.online.account_id) == 1)) { return false; }
    run.action(0, net_command_type::pick_up_ball);
    if (!run.require("practice pickup removes the whole ball row without progress", run.until([&] {
        return !state.online.balls.count(state.online.account_id);
    }) && save_data_to_json(state.online.progress) == progress)) { return false; }
    const auto feet = my_room_player(state)->motion->position;
    drop.placed += glm::vec3(100, 0, 100); run.send(0, drop);
    return run.require("out-of-reach drop request lands at the accepted feet", run.until([&] { return ball_near(feet); })) && check_claims(run) &&
        check_moving_drop(run);
}
