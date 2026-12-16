#pragma once

// Format-1 immutable course container shared by native tools, clients and WASM.
// This layer checks framing, bounded inflation and byte digests; section-specific
// loaders must validate their content before a revision can be sealed/admitted.
#include "game/json_util.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace course_package {
using bytes = std::vector<std::uint8_t>;
using digest = std::array<std::uint8_t, 32>;
constexpr std::uint32_t max_block_bytes = 4 * 1024 * 1024;
constexpr std::uint32_t max_decoded_bytes = 512 * 1024 * 1024;
constexpr std::uint32_t max_blocks = 4096;
enum class section : std::uint32_t {
    manifest = 1, geometry = 2, terrain = 3, vegetation = 4, profile = 5, attribution = 6
};
struct block {
    section kind;
    std::uint32_t index;
    bytes data;
};
struct package {
    digest revision;
    std::vector<block> blocks;
};
struct directory_entry {
    section kind;
    std::uint32_t index;
    std::uint32_t offset;
    std::uint32_t compressed_size;
    std::uint32_t decoded_size;
    digest checksum;
};
// A directory fits within 16 + max_blocks * 56 bytes; no payload is needed.
parsed<std::vector<directory_entry>> inspect_directory(const bytes& prefix, std::uint64_t encoded_size);
parsed<block> decode_block(const directory_entry& entry, const bytes& payload);
constexpr std::uint32_t max_compressed_block_bytes = max_block_bytes + 65536;
// Binary32 arrays preserve loaded bits, including signed zero; non-finite values fail.
parsed<bytes> encode_floats(const std::vector<float>& values);
parsed<std::vector<float>> decode_floats(const bytes& encoded, std::uint32_t count);
digest sha256(const bytes& data);
std::string hex_digest(const digest& hash);
parsed<package> decode(const bytes& encoded);
parsed<bytes> encode(const std::vector<block>& blocks);
// Terrain row deltas are signed 64-bit zigzag varints, with canonical encoding.
bytes encode_deltas(const std::vector<std::int64_t>& deltas);
parsed<std::vector<std::int64_t>> decode_deltas(const bytes& encoded, std::uint32_t count);
}
