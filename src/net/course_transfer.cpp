#include "net/course_transfer.h"

#include "game/content_files.h"
#include "game/course_loader.h"
#include "net/bridge_rows.h"
#include <algorithm>
#include <utility>

namespace {
constexpr std::uint32_t chunk_bytes = 65536;
bool valid_digest(const std::string& value) {
    return value.size() == 64 && value.find_first_not_of("0123456789abcdef") == std::string::npos;
}
std::filesystem::path part_path(const std::filesystem::path& root, const course_definition& course, const std::uint32_t index) {
    return root / course.package_revision / (std::to_string(index) + ".part");
}
std::string checksum(const std::string& value) {
    return course_package::hex_digest(course_package::sha256(course_package::bytes(value.begin(), value.end())));
}
}
void course_transfer::configure(std::string asset_root, std::filesystem::path cache_root) {
    asset_root_ = std::move(asset_root);
    cache_root_ = std::move(cache_root);
    dependency_ = load_simulation_dependency(asset_root_);
}
void course_transfer::cancel_payload(stdb_client* client) {
    if (payload_subscription_ != 0) {
        stdb_unsubscribe(client, payload_subscription_);
        payload_subscription_ = 0;
        stdb_clear_course_transfer(client);
    }
    count_ = 0;
}
void course_transfer::reset(stdb_client* client) {
    forget_package(client);
    catalog_.clear();
    ++catalog_generation_;
}
void course_transfer::forget_package(stdb_client* client) {
    cancel_payload(client);
    course_.reset();
    received_.clear();
    world_id_ = 0;
    size_ = 0;
    ready_ = false;
    pending_ = false;
    confirmation_sent_ = false;
    confirmed_ = false;
    error_.clear();
    deadline_.reset();
}
void course_transfer::fail(stdb_client* client, const std::string& reason) {
    error_ = reason;
    pending_ = false;
    ready_ = false;
    confirmed_ = false;
    deadline_.reset();
    if (reason == "course_integrity_failed" && course_) {
        // Force reacquisition after a failed final digest, including a corrupt
        // partial cache whose local sidecars happened to agree with its bytes.
        for (std::uint32_t index = 0; index < received_.size(); ++index) {
            std::error_code error;
            std::filesystem::remove(part_path(cache_root_, *course_, index).string() + ".sha256", error);
        }
    }
    cancel_payload(client);
}
bool course_transfer::handle(stdb_client* client, const stdb_event& event) {
    if (event.kind == STDB_EVENT_SUBSCRIPTION_FAILED && event.subscription == payload_subscription_ && payload_subscription_ != 0) {
        fail(client, "course_download_failed"); return true;
    }
    if (event.kind == STDB_EVENT_REDUCER_FAILED &&
        (text_of(event.reducer) == "request_course_transfer" || text_of(event.reducer) == "confirm_course_package")) {
        fail(client, "course_download_failed"); return true;
    }
    if (event.kind != STDB_EVENT_ROW) return false;
    if (event.table == STDB_TABLE_COURSE_CATALOG) {
        const auto& row = event.row.course_revision;
        const auto id = text_of(row.course_id);
        const auto revision = text_of(row.revision);
        if (event.change == STDB_ROW_DELETE) {
            const auto found = catalog_.find(id);
            if (found != catalog_.end() && found->second.world_id == row.world_id && found->second.course.package_revision == revision) {
                catalog_.erase(found); ++catalog_generation_;
            }
            return true;
        }
        const auto manifest = text_of(row.manifest);
        if (manifest.size() > chunk_bytes) return true;
        const auto document = parse_json(manifest);
        const auto summary = document ? json_object(*document, "summary") : nullptr;
        const auto par = summary ? json_int(*summary, "total_par") : std::nullopt;
        const auto length = summary ? json_int(*summary, "length_meters") : std::nullopt;
        auto course = parse_course_from_text(manifest);
        if (!course.value || course.value->id != id || !par || *par <= 0 || !length || *length < 0 ||
            !valid_digest(revision) || !valid_digest(text_of(row.profile_digest)) || !dependency_ ||
            text_of(row.core_dependency) != *dependency_ || row.world_id <= 1) return true;
        course.value->package_revision = revision;
        course.value->profile_digest = text_of(row.profile_digest);
        course.value->simulation_dependency = *dependency_;
        catalog_[id] = online_course_listing{std::move(*course.value), row.world_id, *par, *length};
        ++catalog_generation_;
        return true;
    }
    if (event.table == STDB_TABLE_MY_BOOKED_COURSE) {
        const auto& row = event.row.course_revision;
        const auto revision = text_of(row.revision);
        if (event.change == STDB_ROW_DELETE) {
            if (course_ && course_->package_revision == revision && world_id_ == row.world_id && !ready_) forget_package(client);
            return true;
        }
        if (course_ && course_->package_revision == revision && world_id_ == row.world_id) return true;
        forget_package(client);
        const auto manifest = text_of(row.manifest);
        if (manifest.size() > chunk_bytes) { fail(client, "course_integrity_failed"); return true; }
        const auto parsed = parse_course_from_text(manifest);
        if (!parsed.value || parsed.value->id != text_of(row.course_id) || !valid_digest(revision) ||
            !valid_digest(text_of(row.profile_digest)) || !valid_digest(text_of(row.core_dependency)) ||
            row.encoded_size < 16 || row.encoded_size > course_package::max_decoded_bytes || row.world_id <= 1) {
            fail(client, "course_integrity_failed"); return true;
        }
        course_ = *parsed.value;
        course_->package_revision = revision;
        course_->profile_digest = text_of(row.profile_digest);
        course_->simulation_dependency = text_of(row.core_dependency);
        world_id_ = row.world_id;
        size_ = row.encoded_size;
        pending_ = true;
        return true;
    }
    if (event.table == STDB_TABLE_MY_COURSE_ADMISSION) {
        const auto& row = event.row.course_admission;
        if (course_ && row.world_id == world_id_ && text_of(row.revision) == course_->package_revision &&
            text_of(row.profile_digest) == course_->profile_digest) {
            confirmed_ = event.change != STDB_ROW_DELETE;
            if (confirmed_) deadline_.reset();
        }
        return true;
    }
    if (event.table != STDB_TABLE_MY_COURSE_CHUNKS) return false;
    const auto& row = event.row.course_chunk;
    if (event.change == STDB_ROW_DELETE || !course_ || payload_subscription_ == 0 ||
        text_of(row.revision) != course_->package_revision || row.index < first_ || row.index >= first_ + count_) return true;
    const auto expected = std::min(chunk_bytes, size_ - row.index * chunk_bytes);
    if (row.data.len != expected || row.data.data == nullptr || row.digest.len != 64) { fail(client, "course_integrity_failed"); return true; }
    const auto data = text_of(row.data);
    if (checksum(data) != text_of(row.digest)) { fail(client, "course_integrity_failed"); return true; }
    const auto path = part_path(cache_root_, *course_, row.index);
    if (!replace_text_file(path, data) || !replace_text_file(path.string() + ".sha256", text_of(row.digest))) {
        fail(client, "course_download_failed"); return true;
    }
    received_[row.index] = true;
    deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    return true;
}
void course_transfer::prepare(stdb_client* client) {
    if (asset_root_.empty() || cache_root_.empty()) { fail(client, "course_download_failed"); return; }
    if (!dependency_ || *dependency_ != course_->simulation_dependency) { fail(client, "course_integrity_failed"); return; }
    // Installed release packages already cover all courses known at release time.
    if (load_course_package(asset_root_, *course_).value) {
        const auto installed = load_runtime_courses(asset_root_);
        if (installed.value) for (const auto& candidate : *installed.value) {
            if (candidate.package_revision == course_->package_revision) {
                course_->backdrop = candidate.backdrop;
                ready_ = true; pending_ = false; return;
            }
        }
    }
    course_->package_file = (cache_root_ / course_->package_revision / "package.course").string();
    if (auto cached = load_course_package(asset_root_, *course_); cached.value) {
        const auto folder = cache_root_ / course_->package_revision;
        for (const auto& [kind, data] : cached.value->render_assets) {
            if (!replace_text_file(folder / (kind + ".bmp"), std::string(data.begin(), data.end()))) { fail(client, "course_download_failed"); return; }
        }
        course_->backdrop.sky = (folder / "sky.bmp").string();
        course_->backdrop.land = (folder / "land.bmp").string();
        ready_ = true; pending_ = false; return;
    }
    received_.assign((size_ + chunk_bytes - 1) / chunk_bytes, false);
    for (std::uint32_t index = 0; index < received_.size(); ++index) {
        const auto path = part_path(cache_root_, *course_, index);
        std::error_code error;
        const auto length = std::filesystem::file_size(path, error);
        if (error || length != std::min(chunk_bytes, size_ - index * chunk_bytes)) continue;
        const auto data = read_text_file(path);
        const auto digest = read_text_file(path.string() + ".sha256");
        received_[index] = data && digest && valid_digest(*digest) && checksum(*data) == *digest;
    }
    constexpr char payload_query[] = "SELECT * FROM my_course_chunks";
    const stdb_string query{payload_query, sizeof(payload_query) - 1};
    payload_subscription_ = stdb_subscribe(client, &query, 1);
    if (payload_subscription_ == 0) { fail(client, "course_download_failed"); return; }
    pending_ = false;
    request(client);
}
void course_transfer::request(stdb_client* client) {
    const auto missing = std::find(received_.begin(), received_.end(), false);
    if (missing == received_.end()) { install(client); return; }
    first_ = static_cast<std::uint32_t>(missing - received_.begin());
    count_ = 1;
    // Request only missing contiguous pieces, at most sixteen 64 KiB rows.
    while (count_ < 16 && first_ + count_ < received_.size() && !received_[first_ + count_]) ++count_;
    stdb_request_course_transfer(client, course_->package_revision.data(), course_->package_revision.size(), first_, count_);
    deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(60);
}
void course_transfer::install(stdb_client* client) {
    course_package::bytes encoded;
    encoded.reserve(size_);
    for (std::uint32_t index = 0; index < received_.size(); ++index) {
        const auto data = read_text_file(part_path(cache_root_, *course_, index));
        if (!data || data->size() != std::min(chunk_bytes, size_ - index * chunk_bytes)) { fail(client, "course_integrity_failed"); return; }
        encoded.insert(encoded.end(), data->begin(), data->end());
    }
    auto parsed = parse_course_package(encoded, course_->package_revision, course_->simulation_dependency, &*course_);
    if (!parsed.value) { fail(client, "course_integrity_failed"); return; }
    const auto folder = cache_root_ / course_->package_revision;
    for (const auto& [kind, data] : parsed.value->render_assets) {
        if (!replace_text_file(folder / (kind + ".bmp"), std::string(data.begin(), data.end()))) { fail(client, "course_download_failed"); return; }
    }
    // The verified package is the commit marker: no partial install is admitted.
    if (!replace_text_file(course_->package_file, std::string(encoded.begin(), encoded.end()))) { fail(client, "course_download_failed"); return; }
    course_->backdrop.sky = (folder / "sky.bmp").string();
    course_->backdrop.land = (folder / "land.bmp").string();
    ready_ = true;
    cancel_payload(client);
}
void course_transfer::update(stdb_client* client) {
    if (deadline_ && std::chrono::steady_clock::now() > *deadline_) { fail(client, "course_download_failed"); return; }
    if (pending_) prepare(client);
    if (payload_subscription_ != 0 && count_ != 0) {
        bool complete = true;
        for (auto index = first_; index < first_ + count_; ++index) complete = complete && received_[index];
        if (complete) request(client);
    }
    if (ready_ && !confirmation_sent_) {
        stdb_confirm_course_package(client, world_id_, course_->package_revision.data(), course_->package_revision.size(),
            course_->profile_digest.data(), course_->profile_digest.size());
        confirmation_sent_ = true;
        deadline_ = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    }
}
const course_definition* course_transfer::prepared(const std::uint32_t world_id) const {
    return ready_ && confirmed_ && course_ && world_id == world_id_ ? &*course_ : nullptr;
}
bool course_transfer::admitted(const std::uint32_t world_id) const { return prepared(world_id) != nullptr; }
