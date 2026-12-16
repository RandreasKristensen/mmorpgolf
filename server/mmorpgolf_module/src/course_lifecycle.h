// course_revision_drain: catalog changes never change an existing world's ground.
// Included in lib.cpp after the row helpers, before the upload reducers.
namespace {
bool course_admissions_closed(ReducerContext& ctx, const std::string& id) {
    const auto deploy = ctx.db[course_deploy_course_id].find(id);
    return deploy && deploy->maintenance;
}
void schedule_course_drain(ReducerContext& ctx, const std::string& id) {
    if (ctx.db[course_drain_run_course_id].find(id)) return;
    const auto micros = static_cast<std::int64_t>(cached_content()->tuning.server.course_revision_check_seconds * micros_per_second);
    ctx.db[course_drain_run].insert(course_drain_run_row{0,
        ScheduleAt::interval(TimeDuration::from_micros(micros)), id});
}
template <typename Range, typename Erase>
bool course_cleanup_batch(Range&& range, Erase erase) {
    std::vector<std::uint64_t> ids;
    for (const auto& row : range) {
        ids.push_back(row.id);
        if (ids.size() == 64) break;
    }
    for (const auto id : ids) erase(id);
    return !ids.empty();
}
bool retire_course_world(ReducerContext& ctx, const std::uint32_t id) {
    auto world = ctx.db[course_world_world_id].find(id);
    if (!world) return true;
    // Remove at most 64 empty slots. Every retained reservation, including one
    // held by an offline account, prevents retirement regardless of its date.
    std::vector<std::uint64_t> slots;
    for (const auto& slot : ctx.db[tee_slot_world_id].filter(id)) {
        for (const auto& booking : ctx.db[tee_reservation_slot_id].filter(slot.slot_id)) { (void)booking; return false; }
        slots.push_back(slot.slot_id);
        if (slots.size() == 64) break;
    }
    for (const auto slot : slots) ctx.db[tee_slot_slot_id].delete_by_key(slot);
    if (!slots.empty()) return false;
    for (const auto& room : ctx.db[room_world_id].filter(id)) {
        for (const auto& row : ctx.db[room_member_room_id].filter(room.room_id)) { (void)row; return false; }
        for (const auto& row : ctx.db[ball_flight_room_id].filter(room.room_id)) { (void)row; return false; }
        for (const auto& row : ctx.db[avatar_motion_room_id].filter(room.room_id)) { (void)row; return false; }
        for (const auto& row : ctx.db[golf_cart_room_id].filter(room.room_id)) { (void)row; return false; }
    }
    if (!world->retired) {
        world->retired = true;
        ctx.db[course_world_world_id].update(*world);
    }
    // Tombstone precedes all cleanup: late commands cannot reload this world.
    for (const auto& room : ctx.db[room_world_id].filter(id)) {
        if (course_cleanup_batch(ctx.db[left_club_room_id].filter(room.room_id), [&](auto key) { ctx.db[left_club_id].delete_by_key(key); })) return false;
        if (course_cleanup_batch(ctx.db[green_flag_room_id].filter(room.room_id), [&](auto key) { ctx.db[green_flag_id].delete_by_key(key); })) return false;
        if (course_cleanup_batch(ctx.db[practice_ball_room_id].filter(room.room_id), [&](auto key) { ctx.db[practice_ball_id].delete_by_key(key); })) return false;
        if (course_cleanup_batch(ctx.db[body_room_id].filter(room.room_id), [&](auto key) {
            std::vector<std::uint64_t> timers;
            for (const auto& timer : ctx.db[body_expiry_body_id].filter(key)) timers.push_back(timer.scheduled_id);
            for (const auto timer : timers) ctx.db[body_expiry_scheduled_id].delete_by_key(timer);
            ctx.db[body_id].delete_by_key(key);
        })) return false;
        std::vector<std::uint64_t> groups;
        for (const auto& group : ctx.db[golf_group_room_id].filter(room.room_id)) { groups.push_back(group.group_id); if (groups.size() == 64) break; }
        for (const auto key : groups) ctx.db[golf_group_group_id].delete_by_key(key);
        if (!groups.empty()) return false;
        ctx.db[room_room_id].delete_by_key(room.room_id);
        return false;
    }
    return true;
}
void publish_course_world(ReducerContext& ctx, course_deploy_row& deploy, const course_revision_row& stage) {
    const auto current = ctx.db[course_catalog_course_id].find(stage.course_id);
    const auto world = ctx.db[course_world].insert(course_world_row{0, stage.course_id, stage.revision, false});
    const course_catalog_row row{stage.course_id, stage.revision, stage.manifest, stage.profile_digest,
        stage.core_dependency, stage.encoded_size, world.world_id};
    if (current) { deploy.draining_world = current->world_id; ctx.db[course_catalog_course_id].update(row); }
    else ctx.db[course_catalog].insert(row);
    deploy.pending_revision.clear();
}
void progress_course_drain(ReducerContext& ctx, course_deploy_row& deploy) {
    if (deploy.draining_world != 0 && retire_course_world(ctx, deploy.draining_world)) deploy.draining_world = 0;
    if (deploy.draining_world == 0 && !deploy.pending_revision.empty() && !deploy.maintenance) {
        const auto stage = ctx.db[course_revision_revision].find(deploy.pending_revision);
        if (stage && stage->phase == 3 && stage->core_dependency == cached_dependency()) publish_course_world(ctx, deploy, *stage);
    }
    ctx.db[course_deploy_course_id].update(deploy);
    if (deploy.draining_world == 0 && deploy.pending_revision.empty()) {
        if (const auto timer = ctx.db[course_drain_run_course_id].find(deploy.course_id)) ctx.db[course_drain_run_scheduled_id].delete_by_key(timer->scheduled_id);
    } else schedule_course_drain(ctx, deploy.course_id);
}
}
SPACETIMEDB_REDUCER(advance_course_drain, ReducerContext ctx, course_drain_run_row timer) {
    if (ctx.sender() != ctx.database_identity()) return Err(error_internal_only);
    auto deploy = ctx.db[course_deploy_course_id].find(timer.course_id);
    if (deploy) progress_course_drain(ctx, *deploy);
    return Ok();
}
