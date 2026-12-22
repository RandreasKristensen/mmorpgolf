#pragma once
// Shared cart radios (game/radio_share.h). Only a song's hash and timeline are
// kept; whoever is sat in the cart may start it or take it over from the
// revision they saw, the controller changes it freely, and a taken-over
// controller listens on. Listening starts from a seat in the cart.
bool seated_in_cart(const golf_cart_row& cart, const std::uint64_t account) {
    return cart.driver == account || cart.passenger == account || cart.behind_driver == account || cart.behind_passenger == account;
}
radio_session radio_session_of(const cart_radio_row& row) {
    return radio_session{row.cart_owner, row.controller, row.track, row.playing, row.position_ms, row.anchored_at_ms, row.revision};
}
SPACETIMEDB_REDUCER(set_cart_radio, ReducerContext ctx, std::uint64_t expected_room, std::uint64_t cart_owner,
                    std::uint64_t base_revision, std::string track, bool playing, std::int64_t position_ms, std::int64_t at_ms) {
    const auto me = caller_member(ctx);
    if (!me.member) { return refused(me); }
    if (me.member->room_id != expected_room) { return Err(error_not_in_room); }
    const auto cart = ctx.db[golf_cart_owner].find(cart_owner);
    if (!cart || cart->room_id != expected_room) { return Err(error_radio_off); }
    const auto row = ctx.db[cart_radio_cart_owner].find(cart_owner);
    const std::optional<radio_session> session = row ? std::optional<radio_session>(radio_session_of(*row)) : std::nullopt;
    const std::int64_t now = now_unix_ms(ctx);
    const std::uint64_t account = me.member->account_id;
    const auto error = check_radio_change(session, account, seated_in_cart(*cart, account), base_revision, track,
        position_ms, at_ms, now, cached_content()->tuning.server);
    if (!error.empty()) { return Err(error); }
    // One radio at a time: controlling this one ends listening and any other it controlled.
    ctx.db[radio_listener_account_id].delete_by_key(account);
    std::vector<std::uint64_t> others;
    for (const auto& other : ctx.db[cart_radio_controller].filter(account)) {
        if (other.cart_owner != cart_owner) { others.push_back(other.cart_owner); }
    }
    for (const auto other : others) { erase_cart_radio(ctx, other); }
    const cart_radio_row next{cart_owner, expected_room, account, track, playing, position_ms, radio_anchor(at_ms, now),
        row ? row->revision + 1 : 1};
    if (!row) {
        ctx.db[cart_radio].insert(next);
        return Ok();
    }
    if (row->controller != account) {
        ctx.db[radio_listener_account_id].delete_by_key(row->controller);
        ctx.db[radio_listener].insert(radio_listener_row{row->controller, expected_room, cart_owner, false});
    }
    ctx.db[cart_radio_cart_owner].update(next);
    return Ok();
}
SPACETIMEDB_REDUCER(listen_cart_radio, ReducerContext ctx, std::uint64_t expected_room, std::uint64_t cart_owner, bool has_track) {
    const auto me = caller_member(ctx);
    if (!me.member) { return refused(me); }
    if (me.member->room_id != expected_room) { return Err(error_not_in_room); }
    const std::uint64_t account = me.member->account_id;
    const auto row = ctx.db[cart_radio_cart_owner].find(cart_owner);
    if (!row || row->room_id != expected_room || row->controller == account) { return Err(error_radio_off); }
    auto listening = ctx.db[radio_listener_account_id].find(account);
    if (listening && listening->cart_owner == cart_owner) {
        listening->has_track = has_track;
        ctx.db[radio_listener_account_id].update(*listening);
        return Ok();
    }
    const auto cart = ctx.db[golf_cart_owner].find(cart_owner);
    if (!cart || !seated_in_cart(*cart, account)) { return Err(error_radio_not_seated); }
    ctx.db[radio_listener_account_id].delete_by_key(account);
    ctx.db[radio_listener].insert(radio_listener_row{account, expected_room, cart_owner, has_track});
    return Ok();
}
// The controller turning their radio off ends it for everyone; a listener stops listening.
SPACETIMEDB_REDUCER(leave_cart_radio, ReducerContext ctx, std::uint64_t expected_room, std::uint64_t cart_owner) {
    const auto me = caller_member(ctx);
    if (!me.member) { return refused(me); }
    if (me.member->room_id != expected_room) { return Err(error_not_in_room); }
    const std::uint64_t account = me.member->account_id;
    const auto row = ctx.db[cart_radio_cart_owner].find(cart_owner);
    if (row && row->controller == account) {
        erase_cart_radio(ctx, cart_owner);
        return Ok();
    }
    const auto listening = ctx.db[radio_listener_account_id].find(account);
    if (listening && listening->cart_owner == cart_owner) { ctx.db[radio_listener_account_id].delete_by_key(account); }
    return Ok();
}
