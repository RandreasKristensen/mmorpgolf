// Owner-only bounded ingestion. No operation changes active geometry while staging.
SPACETIMEDB_REDUCER(begin_course_upload, ReducerContext ctx, std::string course_id,
    std::string revision, std::string core_dependency, std::uint32_t encoded_size) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    if (!course_digest_valid(revision) || course_id.empty() || course_id == online_hub_course || course_id.size() > 96 ||
        course_id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos ||
        encoded_size < 16 || encoded_size > course_package::max_decoded_bytes ||
        core_dependency != cached_dependency()) return Err(error_invalid_config);
    const auto existing = ctx.db[course_revision_revision].find(revision);
    if (existing && (existing->course_id != course_id || existing->core_dependency != core_dependency ||
        existing->encoded_size != encoded_size)) return Err(error_invalid_config);
    if (!existing) ctx.db[course_revision].insert(course_revision_row{revision, course_id, core_dependency,
        encoded_size, (encoded_size + course_chunk_bytes - 1) / course_chunk_bytes, 0, {}, 0, 0, "", ""});
    const course_transfer_row request{ctx.sender(), revision, 0, 0};
    if (ctx.db[course_transfer_identity].find(ctx.sender())) ctx.db[course_transfer_identity].update(request);
    else ctx.db[course_transfer].insert(request);
    return Ok();
}
SPACETIMEDB_REDUCER(upload_course_chunk, ReducerContext ctx, std::string revision,
    std::uint32_t index, std::vector<std::uint8_t> data, std::string digest) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    const auto stage = ctx.db[course_revision_revision].find(revision);
    if (!stage || index >= stage->chunk_count || data.size() !=
        std::min(course_chunk_bytes, stage->encoded_size - index * course_chunk_bytes) ||
        course_package::hex_digest(course_package::sha256(data)) != digest) return Err(error_invalid_config);
    const auto key = course_payload_key(revision, 0, index);
    if (const auto existing = ctx.db[course_chunk_key].find(key))
        return existing->data == data && existing->digest == digest ? Ok() : Err(error_invalid_config);
    if (stage->phase != 0 || index < stage->hash_cursor) return Err(error_invalid_config);
    ctx.db[course_chunk].insert(course_chunk_row{key, revision, 0, index, std::move(data), digest});
    return Ok();
}
SPACETIMEDB_REDUCER(seal_course_step, ReducerContext ctx, std::string revision) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    auto stage = ctx.db[course_revision_revision].find(revision);
    if (!stage || stage->core_dependency != cached_dependency()) return Err(error_invalid_config);
    if (stage->phase == 3) return Ok();
    if (stage->phase == 0) {
        picosha2::hash256_one_by_one hash;
        if (!stage->hash_state.empty() && !hash.restore_state(std::vector<picosha2::word_t>(stage->hash_state.begin(), stage->hash_state.end())))
            return Err(error_invalid_config);
        // At most sixteen 64 KiB table reads per transaction, persisted SHA state.
        for (std::uint32_t step = 0; step < 16 && stage->hash_cursor < stage->chunk_count; ++step) {
            const auto part = ctx.db[course_chunk_key].find(course_payload_key(revision, 0, stage->hash_cursor));
            if (!part) return Err(error_invalid_config);
            hash.process(part->data.begin(), part->data.end());
            ++stage->hash_cursor;
        }
        const auto state = hash.save_state();
        stage->hash_state.assign(state.begin(), state.end());
        if (stage->hash_cursor == stage->chunk_count) {
            hash.finish();
            if (picosha2::get_hash_hex_string(hash) != revision) return Err(error_invalid_config);
            stage->phase = 1;
            stage->hash_state.clear();
        }
    } else if (stage->phase == 1) {
        const auto directory = course_directory(ctx, *stage);
        if (!directory.value) return Err(error_invalid_config);
        if (stage->block_cursor >= directory.value->size()) return Err(error_invalid_config);
        const auto& entry = (*directory.value)[stage->block_cursor];
        const auto compressed = course_range(ctx, *stage, entry.offset, entry.compressed_size);
        const auto decoded = compressed ? course_package::decode_block(entry, *compressed)
            : parsed<course_package::block>{std::nullopt, "missing block"};
        if (!decoded.value) return Err(error_invalid_config);
        for (std::uint32_t offset = 0; offset < entry.decoded_size; offset += course_chunk_bytes) {
            const auto count = std::min(course_chunk_bytes, entry.decoded_size - offset);
            const auto index = entry.index * 64 + offset / course_chunk_bytes;
            const auto key = course_payload_key(revision, static_cast<std::uint32_t>(entry.kind), index);
            course_package::bytes data(decoded.value->data.begin() + offset, decoded.value->data.begin() + offset + count);
            ctx.db[course_chunk].insert(course_chunk_row{key, revision, static_cast<std::uint32_t>(entry.kind), index,
                std::move(data), ""});
        }
        if (++stage->block_cursor == directory.value->size()) stage->phase = 2;
    } else if (stage->phase == 2) {
        const auto sections = staged_sections(ctx, *stage);
        if (!sections.value) return Err(error_invalid_config);
        const auto parsed = parse_course_sections(*sections.value, stage->core_dependency);
        if (!parsed.value) return Err(std::string(error_invalid_config) + ": " + parsed.error);
        if (parsed.value->course.id != stage->course_id) return Err(std::string(error_invalid_config) + ": course id mismatch");
        auto manifest = parse_json(parsed.value->manifest);
        if (!manifest) return Err(error_invalid_config);
        int par = 0;
        float length = 0.0f;
        for (const auto& hole : parsed.value->holes) {
            par += hole.par;
            length += polyline_length(line_of_play(hole)) * cached_content()->tuning.scale.meters_per_world_unit;
        }
        if (!std::isfinite(length) || length < 0.0f || static_cast<double>(length) > 2147483647.0) return Err(error_invalid_config);
        (*manifest)["summary"] = json{{"total_par", par}, {"length_meters", static_cast<std::int32_t>(std::lround(length))}};
        stage->manifest = manifest->dump();
        if (stage->manifest.size() > course_chunk_bytes) return Err(error_invalid_config);
        stage->profile_digest = parsed.value->course.profile_digest;
        stage->phase = 3;
    } else return Err(error_invalid_config);
    ctx.db[course_revision_revision].update(*stage);
    return Ok();
}
SPACETIMEDB_REDUCER(activate_course_revision, ReducerContext ctx, std::string course_id,
    std::string revision, std::string expected_revision, std::string expected_pending) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    const auto stage = ctx.db[course_revision_revision].find(revision);
    const auto current = ctx.db[course_catalog_course_id].find(course_id);
    const auto intent = ctx.db[course_deploy_course_id].find(course_id);
    if ((intent ? intent->pending_revision : "") != expected_pending ||
        (current ? current->revision : "") != expected_revision || !stage || stage->phase != 3 ||
        stage->course_id != course_id || stage->core_dependency != cached_dependency()) return Err(error_invalid_config);
    if (current && current->revision == revision) return Ok();
    auto deploy = ctx.db[course_deploy_course_id].find(course_id);
    if (!deploy) deploy = ctx.db[course_deploy].insert(course_deploy_row{course_id, 0, "", false});
    // While an older world is still used, only the latest validated intent waits.
    // The catalog CAS above prevents a delayed deploy from replacing a newer one.
    deploy->pending_revision = revision;
    ctx.db[course_deploy_course_id].update(*deploy);
    progress_course_drain(ctx, *deploy);
    return Ok();
}
SPACETIMEDB_REDUCER(cleanup_course_upload, ReducerContext ctx, std::string revision) {
    if (!course_owner(ctx)) return Err(error_owner_only);
    for (const auto& row : ctx.db[course_deploy_pending_revision].filter(revision)) { (void)row; return Err(error_invalid_config); }
    for (const auto& row : ctx.db[course_catalog_revision].filter(revision)) { (void)row; return Err(error_invalid_config); }
    for (const auto& row : ctx.db[course_world_revision].filter(revision)) if (!row.retired) return Err(error_invalid_config);
    if (auto stage = ctx.db[course_revision_revision].find(revision)) {
        stage->phase = 4; // tombstone before removing any bytes; cannot reactivate
        ctx.db[course_revision_revision].update(*stage);
    }
    std::vector<std::string> keys;
    for (const auto& row : ctx.db[course_chunk_revision].filter(revision)) {
        keys.push_back(row.key); if (keys.size() == 64) break;
    }
    for (const auto& key : keys) ctx.db[course_chunk_key].delete_by_key(key);
    if (keys.empty()) ctx.db[course_revision_revision].delete_by_key(revision);
    return Ok();
}
SPACETIMEDB_VIEW(std::vector<course_catalog_row>, course_catalog_entries, Public, AnonymousViewContext ctx) {
    std::vector<course_catalog_row> rows;
    for (const auto& row : ctx.db[course_catalog_world_id].filter(range_from(std::uint32_t{1}))) rows.push_back(row);
    return rows;
}
SPACETIMEDB_VIEW(std::optional<course_revision_row>, my_course_upload, Public, ViewContext ctx) {
    const auto config = ctx.db[server_config_id].find(config_id);
    const auto request = ctx.db[course_transfer_identity].find(ctx.sender());
    if (!config || config->owner != ctx.sender() || !request) return std::nullopt;
    return ctx.db[course_revision_revision].find(request->revision);
}

SPACETIMEDB_REDUCER(request_course_transfer, ReducerContext ctx, std::string revision,
    std::uint32_t first, std::uint32_t count) {
    const auto me = caller(ctx);
    if (!me.player) return Err(me.error);
    const auto stage = ctx.db[course_revision_revision].find(revision);
    if (!stage || stage->phase != 3 || stage->core_dependency != cached_dependency() || count == 0 || count > 16 || first >= stage->chunk_count ||
        count > stage->chunk_count - first) return Err(error_invalid_config);
    bool published = false;
    for (const auto& row : ctx.db[course_world_revision].filter(revision)) if (!row.retired) { published = true; break; }
    if (!published) return Err(error_unknown_course);
    const course_transfer_row request{ctx.sender(), revision, first, count};
    if (ctx.db[course_transfer_identity].find(ctx.sender())) ctx.db[course_transfer_identity].update(request);
    else ctx.db[course_transfer].insert(request);
    return Ok();
}
SPACETIMEDB_REDUCER(clear_course_transfer, ReducerContext ctx) {
    const auto me = caller(ctx);
    if (!me.player) return Err(me.error);
    ctx.db[course_transfer_identity].delete_by_key(ctx.sender());
    return Ok();
}
SPACETIMEDB_VIEW(std::vector<course_chunk_row>, my_course_chunks, Public, ViewContext ctx) {
    std::vector<course_chunk_row> rows;
    const auto request = ctx.db[course_transfer_identity].find(ctx.sender());
    if (!request || request->count > 16) return rows;
    const auto revision = ctx.db[course_revision_revision].find(request->revision);
    if (!revision || revision->phase != 3) return rows;
    for (std::uint32_t index = request->first; index < request->first + request->count; ++index) {
        const auto part = ctx.db[course_chunk_key].find(course_payload_key(request->revision, 0, index));
        if (part) rows.push_back(*part);
    }
    return rows;
}
