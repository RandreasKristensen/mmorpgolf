#include "game/course_package.h"

#include "physics/parallel.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <tuple>
#include <utility>
#include <picosha2.h>
#include <zlib.h>

namespace course_package {
namespace {
constexpr std::size_t header_bytes = 16;
constexpr std::size_t entry_bytes = 56;
constexpr std::array<std::uint8_t, 8> magic = {'M', 'M', 'G', 'C', 'P', 'K', 'G', 0};
void append_u32(bytes& out, const std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) out.push_back(static_cast<std::uint8_t>(value >> shift));
}
std::uint32_t read_u32(const bytes& in, const std::size_t at) {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i) value |= static_cast<std::uint32_t>(in[at + i]) << (8 * i);
    return value;
}
bool valid_kind(const section kind) {
    return kind >= section::manifest && kind <= section::attribution;
}
auto key(const block& value) { return std::make_pair(value.kind, value.index); }
std::string validate_blocks(const std::vector<block>& blocks) {
    if (blocks.empty() || blocks.size() > max_blocks) return "package: invalid block count";
    std::uint64_t total = 0;
    std::array<bool, 6> present{};
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const auto& value = blocks[i];
        if (!valid_kind(value.kind)) return "package: unknown section";
        if (value.data.empty() || value.data.size() > max_block_bytes) return "package: invalid decoded block size";
        const auto kind_index = static_cast<std::size_t>(value.kind) - 1;
        if ((!present[kind_index] && value.index != 0) ||
            (i > 0 && (key(value) <= key(blocks[i - 1]) ||
             (value.kind == blocks[i - 1].kind && value.index != blocks[i - 1].index + 1))))
            return "package: blocks must be sorted with contiguous indices";
        present[kind_index] = true;
        total += value.data.size();
        if (total > max_decoded_bytes) return "package: decoded size limit";
    }
    if (std::find(present.begin(), present.end(), false) != present.end()) return "package: missing required section";
    return {};
}
}

digest sha256(const bytes& data) {
    digest result{};
    picosha2::hash256(data.begin(), data.end(), result.begin(), result.end());
    return result;
}
std::string hex_digest(const digest& hash) {
    return picosha2::bytes_to_hex_string(hash.begin(), hash.end());
}

parsed<bytes> encode(const std::vector<block>& blocks) {
    const auto error = validate_blocks(blocks);
    if (!error.empty()) return {std::nullopt, error};
    bytes result(magic.begin(), magic.end());
    append_u32(result, 1);
    append_u32(result, static_cast<std::uint32_t>(blocks.size()));
    result.resize(header_bytes + blocks.size() * entry_bytes);
    bytes directory;
    for (const auto& value : blocks) {
        uLongf compressed_size = compressBound(static_cast<uLong>(value.data.size()));
        bytes compressed(compressed_size);
        if (compress2(compressed.data(), &compressed_size, value.data.data(),
                      static_cast<uLong>(value.data.size()), Z_BEST_COMPRESSION) != Z_OK)
            return {std::nullopt, "package: compression failed"};
        compressed.resize(compressed_size);
        append_u32(directory, static_cast<std::uint32_t>(value.kind));
        append_u32(directory, value.index);
        append_u32(directory, 1); // zlib
        append_u32(directory, static_cast<std::uint32_t>(result.size()));
        append_u32(directory, static_cast<std::uint32_t>(compressed.size()));
        append_u32(directory, static_cast<std::uint32_t>(value.data.size()));
        const auto hash = sha256(value.data);
        directory.insert(directory.end(), hash.begin(), hash.end());
        result.insert(result.end(), compressed.begin(), compressed.end());
    }
    std::copy(directory.begin(), directory.end(), result.begin() + header_bytes);
    return {std::move(result), {}};
}

parsed<std::vector<directory_entry>> inspect_directory(const bytes& prefix, const std::uint64_t encoded_size) {
    if (prefix.size() < header_bytes || encoded_size < header_bytes || !std::equal(magic.begin(), magic.end(), prefix.begin()) ||
        read_u32(prefix, 8) != 1) return {std::nullopt, "package: invalid magic/version"};
    const auto count = read_u32(prefix, 12);
    if (count < 6 || count > max_blocks || count > (encoded_size - header_bytes) / entry_bytes ||
        header_bytes + count * entry_bytes > prefix.size())
        return {std::nullopt, "package: invalid directory size"};
    std::vector<directory_entry> entries;
    std::size_t end = header_bytes + count * entry_bytes;
    std::uint64_t total = 0;
    std::uint32_t previous_kind = 0;
    std::uint32_t previous_index = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto at = header_bytes + i * entry_bytes;
        const auto kind = read_u32(prefix, at);
        const auto index = read_u32(prefix, at + 4);
        if (kind < 1 || kind > 6 || (i == 0 && kind != 1) ||
            (kind == previous_kind ? index != previous_index + 1
                                   : kind != previous_kind + 1 || index != 0))
            return {std::nullopt, "package: invalid section order/indices"};
        previous_kind = kind;
        previous_index = index;
        const auto offset = read_u32(prefix, at + 12);
        const auto size = read_u32(prefix, at + 16);
        const auto decoded = read_u32(prefix, at + 20);
        if (read_u32(prefix, at + 8) != 1) return {std::nullopt, "package: unknown codec"};
        if (offset != end || size == 0 || size > max_compressed_block_bytes || offset > encoded_size || size > encoded_size - offset)
            return {std::nullopt, "package: overlapping, missing or truncated payload"};
        if (decoded == 0 || decoded > max_block_bytes) return {std::nullopt, "package: decoded block limit"};
        total += decoded;
        if (total > max_decoded_bytes) return {std::nullopt, "package: decoded size limit"};
        digest checksum{};
        std::copy_n(prefix.begin() + at + 24, checksum.size(), checksum.begin());
        entries.push_back({static_cast<section>(kind), index, offset, size, decoded, checksum});
        end += size;
    }
    if (previous_kind != 6) return {std::nullopt, "package: missing required section"};
    if (end != encoded_size) return {std::nullopt, "package: trailing bytes"};
    return {std::move(entries), {}};
}

parsed<block> decode_block(const directory_entry& entry, const bytes& payload) {
    if (payload.size() != entry.compressed_size || payload.size() > max_compressed_block_bytes ||
        entry.decoded_size == 0 || entry.decoded_size > max_block_bytes)
        return {std::nullopt, "package: invalid block size"};
    bytes data(static_cast<std::size_t>(entry.decoded_size) + 1);
    z_stream stream{};
    stream.next_in = const_cast<Bytef*>(payload.data());
    stream.avail_in = static_cast<uInt>(payload.size());
    stream.next_out = data.data();
    stream.avail_out = static_cast<uInt>(data.size());
    if (inflateInit(&stream) != Z_OK) return {std::nullopt, "package: inflate initialization failed"};
    const int status = inflate(&stream, Z_FINISH);
    const bool valid = status == Z_STREAM_END && stream.total_out == entry.decoded_size && stream.total_in == payload.size();
    inflateEnd(&stream);
    if (!valid) return {std::nullopt, "package: invalid compressed length/stream"};
    data.resize(entry.decoded_size);
    if (sha256(data) != entry.checksum) return {std::nullopt, "package: checksum mismatch"};
    return {block{entry.kind, entry.index, std::move(data)}, {}};
}

parsed<package> decode(const bytes& encoded) {
    const auto directory = inspect_directory(encoded, encoded.size());
    if (!directory.value) return {std::nullopt, directory.error};
    // The whole file's digest is the longest piece of work, so it goes first.
    package result;
    std::vector<parsed<block>> blocks(directory.value->size());
    parallel_for(blocks.size() + 1, 1, [&](const std::size_t i) {
        if (i == 0) {
            result.revision = sha256(encoded);
            return;
        }
        const auto& entry = (*directory.value)[i - 1];
        blocks[i - 1] = decode_block(entry, bytes(encoded.begin() + entry.offset,
            encoded.begin() + entry.offset + entry.compressed_size));
    });
    for (auto& value : blocks) {
        if (!value.value) return {std::nullopt, value.error};
        result.blocks.push_back(std::move(*value.value));
    }
    return {std::move(result), {}};
}

parsed<bytes> encode_floats(const std::vector<float>& values) {
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
    if (values.size() > max_block_bytes / sizeof(float)) return {std::nullopt, "package: float count limit"};
    bytes result;
    result.reserve(values.size() * sizeof(float));
    for (const auto value : values) {
        if (!std::isfinite(value)) return {std::nullopt, "package: non-finite float"};
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        append_u32(result, bits);
    }
    return {std::move(result), {}};
}
parsed<std::vector<float>> decode_floats(const bytes& encoded, const std::uint32_t count) {
    if (count > max_block_bytes / sizeof(float) || encoded.size() != static_cast<std::size_t>(count) * 4)
        return {std::nullopt, "package: invalid float array length"};
    std::vector<float> result;
    result.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto bits = read_u32(encoded, static_cast<std::size_t>(i) * 4);
        float value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        if (!std::isfinite(value)) return {std::nullopt, "package: non-finite float"};
        result.push_back(value);
    }
    return {std::move(result), {}};
}

bytes encode_deltas(const std::vector<std::int64_t>& deltas) {
    bytes result;
    for (const auto delta : deltas) {
        std::uint64_t value = (static_cast<std::uint64_t>(delta) << 1) ^
                              (delta < 0 ? std::numeric_limits<std::uint64_t>::max() : 0);
        do {
            const auto part = static_cast<std::uint8_t>(value & 127);
            value >>= 7;
            result.push_back(static_cast<std::uint8_t>(part | (value ? 128 : 0)));
        } while (value);
    }
    return result;
}
parsed<std::vector<std::int64_t>> decode_deltas(const bytes& encoded, const std::uint32_t count) {
    if (count > max_block_bytes / sizeof(std::int64_t) || count > encoded.size())
        return {std::nullopt, "terrain: delta count limit"};
    std::vector<std::int64_t> result;
    result.reserve(count);
    std::size_t at = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        std::uint64_t value = 0;
        unsigned shift = 0;
        for (;;) {
            if (at == encoded.size()) return {std::nullopt, "terrain: truncated varint"};
            const auto part = encoded[at++];
            if (shift == 63 && part > 1) return {std::nullopt, "terrain: varint overflow"};
            value |= static_cast<std::uint64_t>(part & 127) << shift;
            if (!(part & 128)) {
                if (shift && part == 0) return {std::nullopt, "terrain: noncanonical varint"};
                break;
            }
            shift += 7;
            if (shift > 63) return {std::nullopt, "terrain: varint overflow"};
        }
        const auto magnitude = static_cast<std::int64_t>(value >> 1);
        result.push_back((value & 1) ? -magnitude - 1 : magnitude);
    }
    if (at != encoded.size()) return {std::nullopt, "terrain: trailing delta bytes"};
    return {std::move(result), {}};
}
}
