// Support codes, and what the owner does with an account when its player asks
// (docs/privacy.md, tooling/privacy); included in lib.cpp only.

// Makes the caller's support code, or keeps the one that still works.
SPACETIMEDB_REDUCER(create_support_code, ReducerContext ctx) {
    const caller_result me = caller(ctx);
    if (!me.player) {
        return Err(me.error);
    }
    const std::optional<server_config_row> config = ctx.db[server_config_id].find(config_id);
    if (caller_is_guest(ctx) || !config || config->server_secret.size() < min_server_secret_length) {
        return Err(error_no_support_code);
    }
    const std::uint64_t account = me.player->account_id;
    if (const auto kept = ctx.db[support_code_account_id].find(account); kept && kept->expires_at > ctx.timestamp) {
        return Ok();
    }
    delete_support_code(ctx, account);
    const std::string nonce = "support:" + std::to_string(ctx.timestamp.micros_since_epoch()) + ":" + std::to_string(account) + ":";
    std::string code = make_link_code(config->server_secret, nonce + "0");
    for (int attempt = 1; ctx.db[support_code_code].find(code); ++attempt) {
        code = make_link_code(config->server_secret, nonce + std::to_string(attempt));
    }
    const Timestamp expires_at =
        ctx.timestamp + TimeDuration::from_micros(hours_to_micros(cached_content()->tuning.server.support_code_hours));
    ctx.db[support_code].insert(support_code_row{code, account, expires_at});
    ctx.db[support_code_expiry].insert(support_code_expiry_row{0, ScheduleAt::time(expires_at), code});
    return Ok();
}

SPACETIMEDB_REDUCER(expire_support_code, ReducerContext ctx, support_code_expiry_row expiry) {
    if (ctx.sender() != ctx.database_identity()) {
        return Err(error_internal_only);
    }
    const std::optional<support_code_row> code = ctx.db[support_code_code].find(expiry.code);
    if (code && code->expires_at <= ctx.timestamp) {
        ctx.db[support_code_code].delete_by_key(expiry.code);
    }
    return Ok();
}

// Deletes an account at its player's request: what delete_account does, and
// what otherwise outlives an account for a while. A client still connected is
// not signed in from then on; the same login connecting again starts afresh.
SPACETIMEDB_REDUCER(admin_delete_account, ReducerContext ctx, std::uint64_t account_id) {
    if (!course_owner(ctx)) {
        return Err(error_owner_only);
    }
    if (!ctx.db[player_account_id].find(account_id)) {
        return Err(error_unknown_account);
    }
    std::vector<Identity> logins;
    for (const account_login_row& login : ctx.db[account_login_account_id].filter(account_id)) {
        logins.push_back(login.identity);
    }
    delete_account(ctx, account_id);
    for (const Identity& identity : logins) {
        ctx.db[knockout_notice_identity].delete_by_key(identity);
        ctx.db[course_transfer_identity].delete_by_key(identity);
        ctx.db[course_admission_identity].delete_by_key(identity);
    }
    std::vector<std::uint64_t> bodies;
    for (const body_row& fallen : ctx.db[body_account_id].filter(account_id)) {
        bodies.push_back(fallen.id);
    }
    for (const std::uint64_t id : bodies) {
        std::vector<std::uint64_t> expiries;
        for (const body_expiry_row& expiry : ctx.db[body_expiry_body_id].filter(id)) {
            expiries.push_back(expiry.scheduled_id);
        }
        for (const std::uint64_t expiry : expiries) {
            ctx.db[body_expiry_scheduled_id].delete_by_key(expiry);
        }
        ctx.db[body_id].delete_by_key(id);
    }
    return Ok();
}

// Corrects an account's name at its player's request, by claim_name's rules.
SPACETIMEDB_REDUCER(admin_rename_account, ReducerContext ctx, std::uint64_t account_id, std::string name) {
    if (!course_owner(ctx)) {
        return Err(error_owner_only);
    }
    std::optional<player_row> account = ctx.db[player_account_id].find(account_id);
    if (!account || account->display_name.empty()) {
        return Err(error_unknown_account);
    }
    const server_content* content = cached_content();
    if (content == nullptr) {
        return Err(error_server_unavailable);
    }
    const name_check check = check_player_name(name, content->font, content->tuning.server);
    if (!check.error.empty()) {
        return Err(check.error);
    }
    for (const player_row& other : ctx.db[player_name_key].filter(check.key)) {
        if (other.account_id != account_id) {
            return Err(error_name_taken);
        }
    }
    account->display_name = check.name;
    account->name_key = check.key;
    ctx.db[player_account_id].update(*account);
    return Ok();
}
