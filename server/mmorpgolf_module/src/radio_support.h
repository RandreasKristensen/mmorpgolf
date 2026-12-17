#pragma once
// SDK row cleanup for shared cart radios: a session ends with its cart or its
// controller, and its listeners with it.
void erase_cart_radio(ReducerContext& ctx, const std::uint64_t cart_owner) {
    std::vector<std::uint64_t> listeners;
    for (const auto& row : ctx.db[radio_listener_cart_owner].filter(cart_owner)) { listeners.push_back(row.account_id); }
    for (const auto account : listeners) { ctx.db[radio_listener_account_id].delete_by_key(account); }
    ctx.db[cart_radio_cart_owner].delete_by_key(cart_owner);
}
// Leaving a room: the radios in the account's cart or under its control, and its listening.
void erase_radios_of(ReducerContext& ctx, const std::uint64_t account) {
    std::vector<std::uint64_t> carts{account};
    for (const auto& row : ctx.db[cart_radio_controller].filter(account)) { carts.push_back(row.cart_owner); }
    for (const auto cart : carts) { erase_cart_radio(ctx, cart); }
    ctx.db[radio_listener_account_id].delete_by_key(account);
}
