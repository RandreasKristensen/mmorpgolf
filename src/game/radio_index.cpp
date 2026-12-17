#include "game/radio_index.h"

#include "game/course_package.h"

#include <fstream>
#include <iterator>
#include <sstream>
#include <system_error>

namespace {
std::string relative_name(const std::filesystem::path& folder, const std::filesystem::path& song) {
    std::error_code error;
    const std::filesystem::path relative = std::filesystem::relative(song, folder, error);
    return (error ? song : relative).generic_u8string();
}
}

std::filesystem::path music_hash_cache_path(const std::filesystem::path& save_root) {
    return save_root / "music_hashes.txt";
}

std::optional<music_file_stamp> music_stamp_of(const std::filesystem::path& file) {
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(file, error);
    if (error) { return std::nullopt; }
    const auto modified = std::filesystem::last_write_time(file, error);
    if (error) { return std::nullopt; }
    return music_file_stamp{size, static_cast<std::int64_t>(modified.time_since_epoch().count())};
}

std::string music_bytes_hash(const std::vector<std::uint8_t>& bytes) {
    return course_package::hex_digest(course_package::sha256(bytes));
}

std::optional<read_song> read_music_file(const std::filesystem::path& file) {
    const std::optional<music_file_stamp> before = music_stamp_of(file);
    if (!before) { return std::nullopt; }
    std::ifstream in(file, std::ios::binary);
    if (!in) { return std::nullopt; }
    std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) { return std::nullopt; }
    in.close();
    // Written to while read: what was read may be neither version.
    const std::optional<music_file_stamp> after = music_stamp_of(file);
    if (!after || !(*after == *before) || bytes.size() != before->size) { return std::nullopt; }
    std::string hash = music_bytes_hash(bytes);
    return read_song{std::move(bytes), std::move(hash)};
}

music_hash_cache index_music(const std::filesystem::path& folder, const std::vector<std::filesystem::path>& songs,
                             const music_hash_cache& cache) {
    music_hash_cache indexed;
    for (const std::filesystem::path& song : songs) {
        const std::string name = relative_name(folder, song);
        const std::optional<music_file_stamp> stamp = music_stamp_of(song);
        if (!stamp) { continue; }
        const auto known = cache.find(name);
        if (known != cache.end() && known->second.stamp == *stamp) {
            indexed[name] = known->second;
            continue;
        }
        if (const std::optional<read_song> read = read_music_file(song)) {
            indexed[name] = music_hash{*music_stamp_of(song), read->hash};
        }
    }
    return indexed;
}

std::map<std::string, std::filesystem::path> songs_by_hash(const std::filesystem::path& folder,
                                                          const std::vector<std::filesystem::path>& songs,
                                                          const music_hash_cache& cache) {
    std::map<std::string, std::filesystem::path> found;
    for (const std::filesystem::path& song : songs) {
        const auto known = cache.find(relative_name(folder, song));
        if (known != cache.end()) { found.emplace(known->second.hash, song); }
    }
    return found;
}

std::string write_music_hash_cache(const music_hash_cache& cache) {
    std::ostringstream out;
    for (const auto& [name, entry] : cache) {
        out << entry.hash << '\t' << entry.stamp.size << '\t' << entry.stamp.modified << '\t' << name << '\n';
    }
    return out.str();
}

music_hash_cache read_music_hash_cache(const std::string& text) {
    music_hash_cache cache;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') { line.pop_back(); }
        std::istringstream fields(line);
        std::string hash;
        music_hash entry;
        std::string name;
        if (!std::getline(fields, hash, '\t') || !(fields >> entry.stamp.size) || fields.get() != '\t' ||
            !(fields >> entry.stamp.modified) || fields.get() != '\t' || !std::getline(fields, name) || name.empty() ||
            hash.size() != 64) {
            continue;
        }
        entry.hash = hash;
        cache[name] = entry;
    }
    return cache;
}
