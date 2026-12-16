#include "doctest.h"
#include "test_support.h"
#include "game/relief.h"
#include "game/relief_drop.h"
#include "game/relief_tee.h"
#include "game/penalty_area.h"
#include "game/relief_play.h"
#include "game/online_play.h"
#include "game/rangefinder.h"
#include "core/render_frame.h"
#include <limits>
#include "renderer/hud_overlay.h"
#include <glm/gtc/matrix_transform.hpp>

TEST_CASE("relief: scored replay counts the original shot and one penalty; practice is free") {
    auto state = started_hole();
    const glm::vec3 origin = state.ball->position;
    state.ball->position += glm::vec3(0, 0, 30);
    state.ball->strokes = 1;
    state.ball->relief = {true, origin, true, false, false, {}};
    const auto feet = state.player.position;
    open_relief(state);
    REQUIRE(selected_relief(state));
    CHECK(selected_relief(state)->penalty == 1);
    game_input confirm; confirm.interact = true;
    update_relief(state, confirm);
    CHECK(state.ball->strokes == 2);
    CHECK(near(state.ball->position, origin));
    CHECK(state.player.position == feet);
    CHECK(state.ball->place == ball_place::teed);
    state.ball->kind = ball_kind::practice;
    open_relief(state);
    REQUIRE(selected_relief(state)); CHECK(selected_relief(state)->penalty == 0);
}

TEST_CASE("relief: lateral limit and nearer-hole rejection are enforced") {
    const auto state = started_hole();
    const glm::vec3 ball(0, 0, 30), pin(0, 0, 100);
    const relief_context context{true, {0, 0, 0}, false, false, false, {}};
    const auto resolve = [&](glm::vec3 point) { return resolve_relief(state.area, context, ball, pin,
        ball_kind::scored, relief_kind::lateral, point, 1.0f, state.tuning); };
    REQUIRE(resolve({1, 0, 30})); CHECK(resolve({1, 0, 30})->penalty == 1);
    CHECK(!(resolve({2.1f, 0, 30})));
    CHECK(!(resolve({0, 0, 31})));
    CHECK(!(resolve({std::numeric_limits<float>::quiet_NaN(), 0, 30})));
}

TEST_CASE("relief: back-on-line has no distance cap and rejects the wrong side") {
    const auto state = started_hole();
    const relief_context context{true, {}, false, false, false, {}};
    const auto resolve = [&](glm::vec3 point) { return resolve_relief(state.area, context, {0,0,30}, {0,0,100},
        ball_kind::scored, relief_kind::back_on_line, point, 1.0f, state.tuning); };
    CHECK(resolve({0,0,-100})); CHECK(!(resolve({1,0,20}))); CHECK(!(resolve({0,0,40})));
}

TEST_CASE("relief: fixed eyes through impact and control release for both hands") {
    for (const auto hand : {handedness::left, handedness::right}) {
        auto state = started_hole(); state.hand = hand;
        address_looking_down(state);
        REQUIRE(state.mode == game_mode::addressing);
        const auto eye = live_camera_view(state, 60.0f);
        const auto feet = state.player.position;
        start_swing_on_time(state); swing_through(state);
        REQUIRE(state.shot);
        CHECK(near(live_camera_view(state,60.0f).position, eye.position));
        while (state.shot) { update_game(state, {}, .02f); CHECK(state.player.position == feet); }
        const auto before = live_camera_view(state,60.0f);
        update_game(state, {}, .02f);
        const auto after = live_camera_view(state,60.0f);
        CHECK(near(before.position,after.position)); CHECK(near(before.target,after.target));
    }
}

TEST_CASE("relief: approaching address walks rather than placing the golfer immediately") {
    auto state = started_hole();
    const auto before = state.player.position;
    step_up_to_ball(state);
    CHECK(state.player.position == before); REQUIRE(state.address.approaching);
    update_game(state, {}, .016f);
    CHECK(horizontal_distance(state.player.position,before) <= state.tuning.player.walk_speed * .02f);
    finish_approach(state); CHECK(state.mode == game_mode::addressing);
}

TEST_CASE("relief: row codec preserves the last crossing and required state") {
    const relief_context context{true,{1,2,3},true,true,true,{4,5,6}};
    const auto values = relief_values(context);
    const auto decoded = relief_from_values(values.data(), values.size());
    CHECK(decoded.previous == context.previous); CHECK(decoded.crossing == context.crossing);
    CHECK(decoded.available); CHECK(decoded.required); CHECK(decoded.previous_teed);
    CHECK(!(relief_from_values(nullptr,0).available));
}

TEST_CASE("relief: last water entry determines red and yellow relief options") {
    auto state = started_hole();
    const auto water = make_material_zone(material_zone_type::water, {{-5,20},{5,20},{5,40},{-5,40}});
    state.area.zones.push_back(water);
    shot_setup setup; setup.ball_start = {0,0,0};
    shot_result lost; lost.lost = true;
    lost.trajectory = {{0,0,0},{0,0,30},{10,0,30},{0,0,35}};
    const auto context = relief_after_shot(state.area,setup,lost,true);
    REQUIRE(context.crossed); CHECK(context.required);
    CHECK(near(context.crossing.x,5.0f,0.001f));
    const glm::vec3 ball(0,0,35), pin(0,0,100);
    auto choices = relief_options(state.area,context,ball);
    CHECK(std::find(choices.begin(),choices.end(),relief_kind::lateral) != choices.end());
    state.area.zones.back().yellow_penalty_area = true;
    choices = relief_options(state.area,context,ball);
    CHECK(std::find(choices.begin(),choices.end(),relief_kind::lateral) == choices.end());
    CHECK(!(resolve_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::lateral,
        context.crossing + glm::vec3(1,0,-1),1.0f,state.tuning)));
    const auto replay = resolve_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::replay,{},1.0f,state.tuning);
    REQUIRE(replay); CHECK(replay->penalty == 1); CHECK(replay->teed);
}

TEST_CASE("relief: online confirmation waits for the ball row without moving the golfer") {
    auto state = started_hole();
    state.play = play_mode::online;
    state.online.status = net_status::connected;
    state.online.room_ready = true;
    state.online.room = online_room{7,state.place.id,1};
    state.online.account_id = 43;
    state.ball->strokes=1;
    state.ball->relief={true,state.ball->position,true,false,false,{}};
    state.ball->position += glm::vec3(0,0,30);
    const auto ball = state.ball->position;
    const auto feet = state.player.position;
    open_relief(state); REQUIRE(state.relief);
    game_input confirm;confirm.interact=true;update_relief(state,confirm);
    CHECK(state.ball->position==ball); CHECK(state.player.position==feet);
    CHECK(state.hub_flow.ball_request==net_command_type::take_relief);
    REQUIRE(state.relief); REQUIRE(state.relief->submitted);
    const auto expected=*state.relief->submitted;
    auto context=state.ball->relief;context.required=false;
    // An unrelated late resting row must not finish the pending request.
    state.online.balls[43]={0,ball,1,false,ball_kind::scored,-1,0,context};
    ++state.online.ball_updates;
    update_online_play(state,0.0f);
    CHECK(state.hub_flow.ball_request.has_value());
    state.online.balls[43]={0,expected.position,1+expected.penalty,false,ball_kind::scored,-1,0,context};
    ++state.online.ball_updates;
    update_online_play(state,0.0f);
    REQUIRE(state.ball);CHECK(state.ball->strokes==2);
    CHECK(!state.hub_flow.ball_request);CHECK(!state.relief);
    CHECK(state.player.position==feet);
}

TEST_CASE("relief: knee-height drops settle through ball physics within their relief area") {
    const auto state=started_hole();
    const relief_context context{true,{},false,false,false,{}};
    const glm::vec3 ball(0,0,30),pin(0,0,100),point(1,0,30);
    const auto settled=settled_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::lateral,
        point,1.0f,state.tuning,state.place.green_stimp_feet);
    REQUIRE(settled); CHECK(settled->penalty==1);
    CHECK(horizontal_distance(settled->position,ball)<=2.0f);
    CHECK(horizontal_distance(settled->position,pin)>=horizontal_distance(ball,pin));
}

TEST_CASE("relief: tracking raises the gaze and projects the airborne ball near screen centre") {
    for (const auto hand : {handedness::left,handedness::right}) {
        auto state=started_hole();state.hand=hand;
        hit_selected_club(state);REQUIRE(state.shot);
        const auto feet=state.player.position;
        const auto eye=live_camera_view(state,60.0f).position;
        const glm::vec3 target=eye+glm::vec3(7,8,14);
        state.shot->result.trajectory.assign(100,target);
        state.shot->result.rest_position=target;
        state.shot->result.duration=2.0f;
        state.shot->elapsed=0.0f;
        for (int frame=0;frame<25;++frame) { update_game(state,{},0.04f); }
        const auto camera=live_camera_view(state,60.0f);
        CHECK(near(camera.position,eye));CHECK(state.player.position==feet);
        CHECK(camera.target.y>camera.position.y);
        const glm::mat4 matrix=glm::perspective(glm::radians(60.0f),16.0f/9.0f,0.03f,1000.0f)*
            glm::lookAt(camera.position,camera.target,world_up);
        const auto screen=project_to_screen(matrix,target);REQUIRE(screen);
        CHECK(std::abs(screen->x)<0.2f);
        CHECK(std::abs(screen->y)<0.3f);
    }
}

TEST_CASE("relief: bunker drops stay in the same bunker unless taking the two-penalty option") {
    auto state=started_hole();
    auto hole=straight_hole({0,0,0},{0,0,100},40.0f);
    hole.material_zones={make_material_zone(material_zone_type::bunker,{{-5,25},{5,25},{5,35},{-5,35}})};
    play_hole(state,hole);
    const relief_context context{true,{0,0,0},true,false,false,{}};
    const glm::vec3 ball(0,0,30),pin(0,0,100);
    const auto lateral=resolve_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::lateral,{1,0,30},1.0f,state.tuning);
    REQUIRE(lateral);CHECK(lateral->penalty==1);
    CHECK(!resolve_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::back_on_line,{0,0,20},1.0f,state.tuning));
    const auto outside=resolve_relief(state.area,context,ball,pin,ball_kind::scored,relief_kind::bunker_outside,{0,0,20},1.0f,state.tuning);
    REQUIRE(outside);CHECK(outside->penalty==2);
}

TEST_CASE("relief: the first ground practice shot is not a tee shot on either side") {
    const relief_context none;
    CHECK(!teed_for_shot(ball_kind::practice,0,-1,none,{}));
    CHECK(!teed_for_shot(ball_kind::warmup,0,-1,none,{}));
    CHECK(teed_for_shot(ball_kind::practice,0,0,none,{}));
    CHECK(teed_for_shot(ball_kind::scored,0,-1,none,{}));
    const relief_context replay{true,{1,0,2},true,false,false,{}};
    CHECK(teed_for_shot(ball_kind::scored,2,-1,replay,{1,0,2}));
    CHECK(!teed_for_shot(ball_kind::scored,2,-1,replay,{20,0,30}));
    auto state=started_hole();state.ball->kind=ball_kind::practice;state.ball->place=ball_place::at_rest;
    hit_selected_club(state);REQUIRE(state.shot);
    CHECK(!state.ball->relief.previous_teed);
}

TEST_CASE("relief: a playable ball above water still uses the last penalty-area crossing") {
    auto state=started_hole();
    state.area.zones.push_back(make_material_zone(material_zone_type::water,{{-5,20},{5,20},{5,40},{-5,40}}));
    const relief_context context{true,{},false,false,true,{0,10,20}};
    const glm::vec3 ball(0,10,35);
    REQUIRE(penalty_area_at(state.area,ball));
    CHECK(relief_reference(state.area,context,ball)==context.crossing);
    const auto drop=resolve_relief(state.area,context,ball,{0,0,100},ball_kind::scored,
        relief_kind::back_on_line,{0,0,10},1.0f,state.tuning);
    REQUIRE(drop);CHECK(drop->penalty==1);
}

TEST_CASE("relief: opening the picker cannot suspend a golfer in mid-air") {
    auto state=started_hole();state.ball->relief={true,state.ball->position,true,false,false,{}};
    state.player.position.y+=1.0f;
    state.player.vertical={state.player.position.y,-1.0f,false};
    open_relief(state);CHECK(!state.relief);
}
