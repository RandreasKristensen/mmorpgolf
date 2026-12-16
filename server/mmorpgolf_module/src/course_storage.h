// Indexed, bounded readers over immutable revision rows; no global authoritative state.
constexpr std::uint32_t course_chunk_bytes = 65536;
std::string course_payload_key(const std::string& revision, std::uint32_t section, std::uint32_t index) {
    return revision + ":" + std::to_string(section) + ":" + std::to_string(index);
}
bool course_digest_valid(const std::string& value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}
bool course_owner(ReducerContext& ctx) {
    const auto config = ctx.db[server_config_id].find(config_id);
    return config && ctx.sender() == config->owner;
}
std::optional<course_package::bytes> course_range(ReducerContext& ctx, const course_revision_row& revision,
    const std::uint32_t offset, const std::uint32_t length) {
    if (offset > revision.encoded_size || length > revision.encoded_size - offset ||
        length > course_package::max_compressed_block_bytes) return std::nullopt;
    course_package::bytes out;
    out.reserve(length);
    for (std::uint32_t at = offset; at < offset + length;) {
        const auto chunk = ctx.db[course_chunk_key].find(course_payload_key(revision.revision, 0, at / course_chunk_bytes));
        if (!chunk || at % course_chunk_bytes >= chunk->data.size()) return std::nullopt;
        const auto count = std::min<std::uint32_t>(offset + length - at,
            static_cast<std::uint32_t>(chunk->data.size()) - at % course_chunk_bytes);
        out.insert(out.end(), chunk->data.begin() + at % course_chunk_bytes, chunk->data.begin() + at % course_chunk_bytes + count);
        at += count;
    }
    return out;
}
parsed<std::vector<course_package::directory_entry>> course_directory(ReducerContext& ctx, const course_revision_row& row) {
    const auto prefix = course_range(ctx, row, 0, std::min<std::uint32_t>(row.encoded_size, 16 + course_package::max_blocks * 56));
    return prefix ? course_package::inspect_directory(*prefix, row.encoded_size)
        : parsed<std::vector<course_package::directory_entry>>{std::nullopt, "missing package directory"};
}
parsed<course_package::package> staged_sections(ReducerContext& ctx, const course_revision_row& row) {
    const auto directory = course_directory(ctx, row);
    if (!directory.value) return {std::nullopt, directory.error};
    course_package::package package{};
    for (const auto& entry : *directory.value) {
        course_package::bytes decoded;
        for (std::uint32_t offset = 0; offset < entry.decoded_size; offset += course_chunk_bytes) {
            // Validated decoded blocks are split at the same transport-safe size.
            const auto part = ctx.db[course_chunk_key].find(course_payload_key(row.revision,
                static_cast<std::uint32_t>(entry.kind), entry.index * 64 + offset / course_chunk_bytes));
            if (!part || part->data.size() != std::min(course_chunk_bytes, entry.decoded_size - offset))
                return {std::nullopt, "missing validated block"};
            decoded.insert(decoded.end(), part->data.begin(), part->data.end());
        }
        package.blocks.push_back({entry.kind, entry.index, std::move(decoded)});
    }
    return {std::move(package), {}};
}

std::optional<course_definition> table_course_definition(ReducerContext& ctx, const std::string& id, const std::uint32_t world_id = 0) {
    if (world_id != 0) {
        const auto world = ctx.db[course_world_world_id].find(world_id);
        if (!world || world->retired || world->course_id != id) return std::nullopt;
        const auto revision = ctx.db[course_revision_revision].find(world->revision);
        return revision && revision->phase == 3 && revision->core_dependency == cached_dependency()
            ? parse_course_from_text(revision->manifest).value : std::nullopt;
    }
    const auto catalog = ctx.db[course_catalog_course_id].find(id);
    return catalog && catalog->core_dependency == cached_dependency()
        ? parse_course_from_text(catalog->manifest).value : std::nullopt;
}
std::uint32_t table_course_world(ReducerContext& ctx, const std::string& id) {
    if (id == online_hub_course) return course_world_id;
    const auto catalog = ctx.db[course_catalog_course_id].find(id);
    return catalog ? catalog->world_id : 0;
}
server_course_handle table_course(ReducerContext& ctx, const std::string& id, std::uint32_t world_id = 0) {
    if (id == online_hub_course) return cached_hub();
    if (world_id == 0) world_id = table_course_world(ctx, id);
    const auto world = ctx.db[course_world_world_id].find(world_id);
    if (!world || world->retired || world->course_id != id) return nullptr;
    const auto revision = ctx.db[course_revision_revision].find(world->revision);
    if (!revision || revision->phase != 3 || revision->core_dependency != cached_dependency()) return nullptr;
    return cached_revision(world->revision, [&ctx, &revision]() -> parsed<loaded_course_package> {
        const auto sections = staged_sections(ctx, *revision);
        return sections.value ? parse_course_sections(*sections.value, revision->core_dependency)
            : parsed<loaded_course_package>{std::nullopt, sections.error};
    });
}
