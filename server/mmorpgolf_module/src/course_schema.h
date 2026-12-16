// Immutable course payloads are private. Only catalog metadata is public.
struct course_revision_row {
    std::string revision;
    std::string course_id;
    std::string core_dependency;
    std::uint32_t encoded_size;
    std::uint32_t chunk_count;
    std::uint32_t hash_cursor;
    std::vector<std::uint32_t> hash_state;
    std::uint32_t block_cursor;
    std::uint8_t phase; // 0 bytes, 1 blocks, 2 semantic validation, 3 sealed
    std::string manifest;
    std::string profile_digest;
};
SPACETIMEDB_STRUCT(course_revision_row, revision, course_id, core_dependency, encoded_size, chunk_count,
    hash_cursor, hash_state, block_cursor, phase, manifest, profile_digest)
SPACETIMEDB_TABLE(course_revision_row, course_revision, Private)
FIELD_PrimaryKey(course_revision, revision)
FIELD_Index(course_revision, course_id)

struct course_chunk_row {
    std::string key;
    std::string revision;
    std::uint32_t section;
    std::uint32_t index;
    std::vector<std::uint8_t> data;
    std::string digest;
};
SPACETIMEDB_STRUCT(course_chunk_row, key, revision, section, index, data, digest)
SPACETIMEDB_TABLE(course_chunk_row, course_chunk, Private)
FIELD_PrimaryKey(course_chunk, key)
FIELD_Index(course_chunk, revision)

// A world never changes revision. Hub uses world 1, imported worlds start at 2.
struct course_world_row {
    std::uint32_t world_id;
    std::string course_id;
    std::string revision;
    bool retired;
};
SPACETIMEDB_STRUCT(course_world_row, world_id, course_id, revision, retired)
SPACETIMEDB_TABLE(course_world_row, course_world, Private)
FIELD_PrimaryKeyAutoInc(course_world, world_id)
FIELD_Index(course_world, revision)

struct course_catalog_row {
    std::string course_id;
    std::string revision;
    std::string manifest;
    std::string profile_digest;
    std::string core_dependency;
    std::uint32_t encoded_size;
    std::uint32_t world_id;
};
SPACETIMEDB_STRUCT(course_catalog_row, course_id, revision, manifest, profile_digest, core_dependency, encoded_size, world_id)
SPACETIMEDB_TABLE(course_catalog_row, course_catalog, Private)
FIELD_PrimaryKey(course_catalog, course_id)

FIELD_Index(course_catalog, revision)
struct course_transfer_row {
    Identity identity;
    std::string revision;
    std::uint32_t first;
    std::uint32_t count;
};
SPACETIMEDB_STRUCT(course_transfer_row, identity, revision, first, count)
SPACETIMEDB_TABLE(course_transfer_row, course_transfer, Private)
FIELD_PrimaryKey(course_transfer, identity)

FIELD_Index(course_catalog, world_id)
FIELD_Index(course_world, course_id)

// Exactly one current world (catalog), one draining world and latest pending intent.
struct course_deploy_row {
    std::string course_id;
    std::uint32_t draining_world;
    std::string pending_revision;
    bool maintenance;
};
SPACETIMEDB_STRUCT(course_deploy_row, course_id, draining_world, pending_revision, maintenance)
SPACETIMEDB_TABLE(course_deploy_row, course_deploy, Private)
FIELD_PrimaryKey(course_deploy, course_id)
FIELD_Index(course_deploy, pending_revision)

struct course_drain_run_row {
    std::uint64_t scheduled_id;
    ScheduleAt scheduled_at;
    std::string course_id;
};
SPACETIMEDB_STRUCT(course_drain_run_row, scheduled_id, scheduled_at, course_id)
SPACETIMEDB_TABLE(course_drain_run_row, course_drain_run, Private)
FIELD_PrimaryKeyAutoInc(course_drain_run, scheduled_id)
FIELD_Unique(course_drain_run, course_id)
SPACETIMEDB_SCHEDULE(course_drain_run, 1, advance_course_drain)

struct course_admission_row {
    Identity identity;
    ConnectionId connection;
    std::uint32_t world_id;
    std::string revision;
    std::string profile_digest;
};
SPACETIMEDB_STRUCT(course_admission_row, identity, connection, world_id, revision, profile_digest)
SPACETIMEDB_TABLE(course_admission_row, course_admission, Private)
FIELD_PrimaryKey(course_admission, identity)
