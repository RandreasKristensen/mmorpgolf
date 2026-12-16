// Golf relief adapter, included only in lib.cpp's SDK translation unit.
// The ball and penalty change together; the shared rules decide the result.
#include "game/relief_drop.h"
#include <algorithm>
#include <cstdint>

SPACETIMEDB_REDUCER(take_relief, ReducerContext ctx, std::uint64_t expected_room, std::int32_t stroke,
    std::uint8_t choice, float x, float y, float z) {
    const auto me = landed_first(ctx, caller_member(ctx));
    if (!me.member) { return refused(me); }
    if (me.member->room_id != expected_room) { return Err(error_not_in_room); }
    const auto account = me.member->account_id;
    if (dap_busy(ctx, account)) { return Err(error_not_available); }
    const auto course = member_course(ctx, *me.member);
    auto ball = ctx.db[ball_account_id].find(account);
    const auto mover = ctx.db[motion_state_account_id].find(account);
    if (!course || !ball || ball->in_cup || !mover || in_cart(static_cast<motion_mode>(mover->mode)) ||
        ball->rests_at > ctx.timestamp || choice > static_cast<std::uint8_t>(relief_kind::bunker_outside)) {
        return Err(error_not_available);
    }
    if (stroke != ball->stroke_count) { return Err(error_wrong_stroke); }
    const auto context = relief_from_values(ball->relief.data(), ball->relief.size());
    float length = 0.0f;
    for (const auto& club : cached_content()->clubs) {
        if (club.club_class != "putter") { length = std::max(length, club.spec.length_meters); }
    }
    const auto& tuning = cached_content()->tuning;
    const glm::vec3 pin = ball->hole >= 0 && static_cast<std::size_t>(ball->hole) < course->area.cups.size()
        ? course->area.cups[static_cast<std::size_t>(ball->hole)].centre : glm::vec3(ball->x, ball->y, ball->z + 1);
    const auto result = settled_relief(course->area, context, {ball->x, ball->y, ball->z}, pin,
        static_cast<ball_kind>(ball->kind), static_cast<relief_kind>(choice), {x, y, z},
        length / tuning.scale.meters_per_world_unit, tuning, course->course.green_stimp_feet);
    if (!result) { return Err(error_not_available); }
    ball->x = result->position.x; ball->y = result->position.y; ball->z = result->position.z;
    ball->stroke_count += result->penalty;
    ball->placed_at = ctx.timestamp.micros_since_epoch();
    auto settled = context; settled.required = false;
    const auto values = relief_values(settled);
    ball->relief.assign(values.begin(), values.end());
    ctx.db[ball_account_id].update(*ball);
    return Ok();
}

