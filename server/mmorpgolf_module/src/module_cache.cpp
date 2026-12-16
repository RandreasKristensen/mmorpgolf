#include "module_cache.h"

#include "embedded_content.h"
#include "immutable_cache.h"
#include "course_memory.h"

#include <zlib.h>
#include <spacetimedb.h>

#include <map>
#include <optional>
#include <string>
#include <utility>

namespace {
struct module_cache {
    bool loaded = false;
    std::string bundle;  // the inflated embedded content; `files` views into it
    content_files files;
    server_content_load_result content;
    std::string dependency;
    immutable_cache<server_course> courses;
};

module_cache cache;

// Empty unless the gzip stream inflates to exactly `size` bytes.
std::string inflate_gzip(const unsigned char* data, const std::size_t data_size, const std::size_t size) {
    std::string out(size, '\0');
    z_stream stream{};
    if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
        return {};
    }
    stream.next_in = const_cast<unsigned char*>(data);
    stream.avail_in = static_cast<uInt>(data_size);
    stream.next_out = reinterpret_cast<unsigned char*>(out.data());
    stream.avail_out = static_cast<uInt>(size);
    const int result = inflate(&stream, Z_FINISH);
    const bool whole = result == Z_STREAM_END && stream.total_out == size;
    inflateEnd(&stream);
    return whole ? out : std::string();
}

module_cache& loaded_cache() {
    if (!cache.loaded) {
        cache.loaded = true;
        cache.bundle = inflate_gzip(embedded_gzip, embedded_gzip_size, embedded_content_size);
        if (cache.bundle.size() != embedded_content_size) {
            cache.content.error = "the module's embedded content does not inflate";
            return cache;
        }
        for (std::size_t i = 0; i < embedded_file_count; ++i) {
            cache.files.emplace(embedded_files[i].path,
                                std::string_view(cache.bundle).substr(embedded_files[i].offset, embedded_files[i].size));
        }
        cache.content = parse_server_content(cache.files);
        cache.dependency = simulation_dependency_hash(cache.files);
    }
    return cache;
}
}

const server_content* cached_content() {
    const module_cache& loaded = loaded_cache();
    return loaded.content.content ? &*loaded.content.content : nullptr;
}

const std::string& content_error() {
    return loaded_cache().content.error;
}

server_course_handle cached_hub() {
    auto& loaded = loaded_cache();
    if (!loaded.content.content || !loaded.content.content->hub) return {};
    const auto& id = loaded.content.content->hub->id;
    if (const auto found = loaded.courses.find(id)) return found;
    auto built = build_server_course(loaded.files, *loaded.content.content, id);
    if (!built) return {};
    const auto bytes = server_course_bytes(*built);
    const auto result = loaded.courses.insert(id, std::move(*built), bytes,
        static_cast<std::size_t>(loaded.content.content->tuning.server.course_cache_mib) * 1024 * 1024);
    if (!result) LOG_WARN("course cache capacity failure: hub requires " + std::to_string(bytes) + " accounted bytes");
    return result;
}

const std::string& cached_dependency() { return loaded_cache().dependency; }

server_course_handle cached_revision(const std::string& revision,
    const std::function<parsed<loaded_course_package>()>& reader) {
    auto& loaded = loaded_cache();
    if (!loaded.content.content) return {};
    const auto key = revision + ":" + loaded.dependency;
    if (const auto found = loaded.courses.find(key)) return found;
    auto source = reader();
    if (!source.value) return {};
    auto built = build_server_package(std::move(*source.value), *loaded.content.content);
    const auto bytes = server_course_bytes(built);
    const auto result = loaded.courses.insert(key, std::move(built), bytes,
        static_cast<std::size_t>(loaded.content.content->tuning.server.course_cache_mib) * 1024 * 1024);
    if (!result) LOG_WARN("course cache capacity failure: " + revision + " requires " + std::to_string(bytes) + " accounted bytes");
    return result;
}
