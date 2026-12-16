// A reservation resolves immutable metadata even after the catalog changes.
// Confirmation belongs to this live connection and never survives reconnect.
namespace {
template <typename Context>
std::optional<course_catalog_row> booked_course_package(const Context& ctx) {
    const auto login = ctx.db[account_login_identity].find(ctx.sender());
    const auto booking = login ? ctx.db[tee_reservation_account_id].find(login->account_id) : std::optional<tee_reservation_row>{};
    const auto slot = booking ? ctx.db[tee_slot_slot_id].find(booking->slot_id) : std::optional<tee_slot_row>{};
    const auto world = slot ? ctx.db[course_world_world_id].find(slot->world_id) : std::optional<course_world_row>{};
    if (!world || world->retired || !booking || booking->completed) return std::nullopt;
    const auto revision = ctx.db[course_revision_revision].find(world->revision);
    if (!revision || revision->phase != 3 || revision->core_dependency != cached_dependency()) return std::nullopt;
    return course_catalog_row{world->course_id, revision->revision, revision->manifest,
        revision->profile_digest, revision->core_dependency, revision->encoded_size, world->world_id};
}
bool course_package_admitted(ReducerContext& ctx, const std::uint32_t world_id) {
    const auto pinned = booked_course_package(ctx);
    const auto admitted = ctx.db[course_admission_identity].find(ctx.sender());
    return pinned && admitted && pinned->world_id == world_id && admitted->world_id == world_id &&
        admitted->connection == caller_connection(ctx) && admitted->revision == pinned->revision &&
        admitted->profile_digest == pinned->profile_digest;
}
}
SPACETIMEDB_VIEW(std::optional<course_catalog_row>, my_booked_course, Public, ViewContext ctx) {
    return booked_course_package(ctx);
}
SPACETIMEDB_VIEW(std::optional<course_admission_row>, my_course_admission, Public, ViewContext ctx) {
    const auto admitted = ctx.db[course_admission_identity].find(ctx.sender());
    const auto login = ctx.db[account_login_identity].find(ctx.sender());
    const auto session = login ? ctx.db[session_account_id].find(login->account_id) : std::optional<session_row>{};
    return admitted && session && session->identity == ctx.sender() && session->connection_id == admitted->connection
        ? admitted : std::nullopt;
}
SPACETIMEDB_REDUCER(confirm_course_package, ReducerContext ctx, std::uint32_t world_id,
    std::string revision, std::string profile_digest) {
    const auto me = caller(ctx);
    if (!me.player) return Err(me.error);
    const auto pinned = booked_course_package(ctx);
    if (!pinned || pinned->world_id != world_id || pinned->revision != revision ||
        pinned->profile_digest != profile_digest || course_admissions_closed(ctx, pinned->course_id))
        return Err("course_integrity_failed");
    if (course_package_admitted(ctx, world_id)) return Ok();
    const course_admission_row row{ctx.sender(), caller_connection(ctx), world_id, revision, profile_digest};
    if (ctx.db[course_admission_identity].find(ctx.sender())) ctx.db[course_admission_identity].update(row);
    else ctx.db[course_admission].insert(row);
    return Ok();
}
