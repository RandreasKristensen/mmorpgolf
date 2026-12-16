// Explicit owner fallback. Normal revision draining never removes a player.
// Reuses normal room departure so completed progress stays and unfinished play ends.
SPACETIMEDB_REDUCER(set_course_maintenance, ReducerContext ctx, std::string course_id, bool enabled) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    if (!ctx.db[course_catalog_course_id].find(course_id)) return Err(error_unknown_course);
    auto deploy = ctx.db[course_deploy_course_id].find(course_id);
    if (!deploy) deploy = ctx.db[course_deploy].insert(course_deploy_row{course_id, 0, "", enabled});
    deploy->maintenance = enabled;
    ctx.db[course_deploy_course_id].update(*deploy);
    if (!enabled) progress_course_drain(ctx, *deploy);
    return Ok();
}
SPACETIMEDB_REDUCER(maintain_course_step, ReducerContext ctx, std::string course_id) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    const auto deploy = ctx.db[course_deploy_course_id].find(course_id);
    const auto current = ctx.db[course_catalog_course_id].find(course_id);
    if (!deploy || !deploy->maintenance || !current) return Err(error_invalid_config);
    const auto hub = cached_hub();
    if (!hub) return Err(error_unknown_course);
    std::vector<std::uint64_t> accounts;
    for (const auto world : {current->world_id, deploy->draining_world}) {
        if (world == 0) continue;
        for (const auto& room : ctx.db[room_world_id].filter(world)) {
            for (const auto& member : ctx.db[room_member_room_id].filter(room.room_id)) {
                accounts.push_back(member.account_id);
                if (accounts.size() == 8) break;
            }
            if (accounts.size() == 8) break;
        }
        if (accounts.size() == 8) break;
    }
    for (const auto account : accounts) {
        // land_flight_of(false), cart timers and movement are handled by leave_room_state.
        enter_course(ctx, account, *hub, false);
        if (const auto booking = ctx.db[tee_reservation_account_id].find(account)) erase_reservation(ctx, *booking);
    }
    if (!accounts.empty()) return Ok();
    // At most one slot's reservations per call (a group is bounded by group_capacity).
    for (const auto world : {current->world_id, deploy->draining_world}) {
        if (world == 0) continue;
        for (const auto& slot : ctx.db[tee_slot_world_id].filter(world)) {
            std::vector<tee_reservation_row> bookings;
            for (const auto& booking : ctx.db[tee_reservation_slot_id].filter(slot.slot_id)) bookings.push_back(booking);
            for (const auto& booking : bookings) erase_reservation(ctx, booking);
            if (bookings.empty()) ctx.db[tee_slot_slot_id].delete_by_key(slot.slot_id);
            return Ok();
        }
    }
    return Ok();
}
SPACETIMEDB_VIEW(std::optional<course_deploy_row>, my_course_deployment, Public, ViewContext ctx) {
    const auto config = ctx.db[server_config_id].find(config_id);
    const auto request = ctx.db[course_transfer_identity].find(ctx.sender());
    if (!config || config->owner != ctx.sender() || !request) return std::nullopt;
    const auto revision = ctx.db[course_revision_revision].find(request->revision);
    return revision ? ctx.db[course_deploy_course_id].find(revision->course_id) : std::nullopt;
}
