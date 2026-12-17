#pragma once

// The music folder's songs by the SHA-256 of their bytes, so a shared radio's
// song (game/radio_share.h) is found by content, whatever its name: renamed
// copies match, edited tags or another encoding do not. Hashes are kept in a
// cache file beside the settings, each with the file's size and write time;
// a file whose size or time changed is hashed again, and one that changes
// while it is read is left out until it settles. Runs on the radio's worker
// thread (audio/radio_feed.h), never the frame's. No SDL.

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

// <save_root>/music_hashes.txt, beside settings_file_path's settings.json.
std::filesystem::path music_hash_cache_path(const std::filesystem::path& save_root);

struct music_file_stamp {
    std::uintmax_t size = 0;
    std::int64_t modified = 0;  // the file system's write time, in its own ticks
    bool operator==(const music_file_stamp& other) const { return size == other.size && modified == other.modified; }
};

struct music_hash {
    music_file_stamp stamp;
    std::string hash;  // lowercase hex
};

// Hashes by a song's path below the music folder (generic form).
using music_hash_cache = std::map<std::string, music_hash>;

std::optional<music_file_stamp> music_stamp_of(const std::filesystem::path& file);
// The hash of `bytes`, lowercase hex.
std::string music_bytes_hash(const std::vector<std::uint8_t>& bytes);
// The file's bytes and their hash; none when it cannot be read or changes while read.
struct read_song {
    std::vector<std::uint8_t> bytes;
    std::string hash;
};
std::optional<read_song> read_music_file(const std::filesystem::path& file);

// The cache for `songs` (paths in `folder`, from list_music_files): what
// `cache` knew of a song whose stamp still holds, the rest hashed now. Songs
// gone, unreadable or changing are left out.
music_hash_cache index_music(const std::filesystem::path& folder, const std::vector<std::filesystem::path>& songs,
                             const music_hash_cache& cache);

// The song to play for each hash: of identical files, the first in natural order.
std::map<std::string, std::filesystem::path> songs_by_hash(const std::filesystem::path& folder,
                                                          const std::vector<std::filesystem::path>& songs,
                                                          const music_hash_cache& cache);

// The cache file's text, a line a song; reading skips any line it cannot read.
std::string write_music_hash_cache(const music_hash_cache& cache);
music_hash_cache read_music_hash_cache(const std::string& text);
