#include "game/course_package.h"
#include <picosha2.h>
#include "game/course_snapshot.h"
#include <doctest.h>
#include <algorithm>
#include <limits>
#include <cstring>
#include <cmath>

namespace {
std::vector<course_package::block> sample_blocks() {
    std::vector<course_package::block> blocks;
    for (unsigned i = 1; i <= 6; ++i)
        blocks.push_back({static_cast<course_package::section>(i), 0, {1, 2, 3, 0, 255}});
    return blocks;
}
void put_u32(course_package::bytes& data, const std::size_t offset, const std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) data[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
}
}
TEST_CASE("course package: SHA-256 known vectors") {
    using namespace course_package;
    CHECK(hex_digest(sha256({})) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hex_digest(sha256({'a', 'b', 'c'})) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hex_digest(sha256(bytes(1000000, 'a'))) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}
TEST_CASE("course package: exact bytes and stable revision") {
    using namespace course_package;
    const auto source = sample_blocks();
    const auto encoded = encode(source);
    REQUIRE(encoded.value);
    CHECK(encode(source).value == encoded.value);
    const auto decoded = decode(*encoded.value);
    REQUIRE(decoded.value);
    CHECK(decoded.value->revision == sha256(*encoded.value));
    REQUIRE(decoded.value->blocks.size() == source.size());
    for (std::size_t i = 0; i < source.size(); ++i) {
        CHECK(decoded.value->blocks[i].kind == source[i].kind);
        CHECK(decoded.value->blocks[i].index == source[i].index);
        CHECK(decoded.value->blocks[i].data == source[i].data);
    }
}
TEST_CASE("course package: rejects malformed directory and compressed payload") {
    using namespace course_package;
    const auto good = encode(sample_blocks());
    REQUIRE(good.value);
    for (std::size_t size = 0; size < good.value->size(); ++size) {
        const bytes truncated(good.value->begin(), good.value->begin() + size);
        CHECK(!(decode(truncated).value));
    }
    for (const auto offset : {0u, 8u, 12u, 16u, 20u, 24u, 28u, 32u, 36u, 40u}) {
        auto corrupt = *good.value;
        put_u32(corrupt, offset, 0xffffffff);
        CHECK(!(decode(corrupt).value));
    }
    auto corrupt = *good.value;
    corrupt.back() ^= 1;
    CHECK(!(decode(corrupt).value));
    corrupt = *good.value;
    corrupt.push_back(0);
    CHECK(!(decode(corrupt).value));
    corrupt = *good.value;
    put_u32(corrupt, 36, max_block_bytes + 1);
    CHECK(!(decode(corrupt).value));
    // Correct zlib data must still agree with its declared decoded size.
    corrupt = *good.value;
    put_u32(corrupt, 36, 4);
    CHECK(!(decode(corrupt).value));
    corrupt = *good.value;
    put_u32(corrupt, 36, 6);
    CHECK(!(decode(corrupt).value));
}
TEST_CASE("course package: section completeness and contiguous block indices") {
    using namespace course_package;
    auto blocks = sample_blocks();
    blocks.pop_back();
    CHECK(!(encode(blocks).value));
    blocks = sample_blocks();
    blocks[0].index = 1;
    CHECK(!(encode(blocks).value));
    blocks = sample_blocks();
    blocks[1] = blocks[0];
    CHECK(!(encode(blocks).value));
    blocks = sample_blocks();
    blocks[0].data.clear();
    CHECK(!(encode(blocks).value));
    blocks = sample_blocks();
    blocks[0].data.resize(max_block_bytes + 1);
    CHECK(!(encode(blocks).value));
}
TEST_CASE("course package: terrain deltas cover full signed range without overflow") {
    using namespace course_package;
    const std::vector<std::int64_t> values = {0, 1, -1, 127, -128, 2147483648LL,
        std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()};
    const auto decoded = decode_deltas(encode_deltas(values), static_cast<std::uint32_t>(values.size()));
    REQUIRE(decoded.value);
    CHECK(*decoded.value == values);
    CHECK(!(decode_deltas({128}, 1).value));
    CHECK(!(decode_deltas({128, 0}, 1).value));
    CHECK(!(decode_deltas(bytes(11, 255), 1).value));
    CHECK(!(decode_deltas({0, 0}, 1).value));
    CHECK(!(decode_deltas({}, 1).value));
    CHECK(!(decode_deltas({0}, max_block_bytes).value));
}

TEST_CASE("course package: binary32 preserves bits and rejects non-finite values") {
    using namespace course_package;
    const std::vector<float> values = {0.0f, -0.0f, 0.01f, -1048575.875f,
        std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max()};
    const auto encoded = encode_floats(values);
    REQUIRE(encoded.value);
    CHECK((*encoded.value)[7] == 128); // the sign of negative zero is retained
    const auto decoded = decode_floats(*encoded.value, static_cast<std::uint32_t>(values.size()));
    REQUIRE(decoded.value);
    CHECK(std::memcmp(values.data(), decoded.value->data(), values.size() * sizeof(float)) == 0);
    CHECK(!(decode_floats(*encoded.value, 1).value));
    CHECK(!(decode_floats({}, 0xffffffff).value));
    CHECK(!(encode_floats({std::numeric_limits<float>::infinity()}).value));
    CHECK(!(encode_floats({std::numeric_limits<float>::quiet_NaN()}).value));
    CHECK(!(decode_floats({0, 0, 128, 127}, 1).value));
    CHECK(!(decode_floats({0, 0, 192, 127}, 1).value));
}

// Independently framed with Python struct, zlib and hashlib, rather than the C++ writer.
TEST_CASE("course package: independent Python fixture verifies framing and SHA") {
    using namespace course_package;
    const std::string hex =
        "4d4d4743504b47000100000006000000010000000000000001000000600100000d00000005000000a7db3014d470471b924e"
        "55d6abc7706002af84259e816d3ee3be8d49b0d533900200000000000000010000006d0100000d00000005000000a7db3014"
        "d470471b924e55d6abc7706002af84259e816d3ee3be8d49b0d533900300000000000000010000007a0100000d0000000500"
        "0000a7db3014d470471b924e55d6abc7706002af84259e816d3ee3be8d49b0d5339004000000000000000100000087010000"
        "0d00000005000000a7db3014d470471b924e55d6abc7706002af84259e816d3ee3be8d49b0d5339005000000000000000100"
        "0000940100000d00000005000000a7db3014d470471b924e55d6abc7706002af84259e816d3ee3be8d49b0d5339006000000"
        "0000000001000000a10100000d00000005000000a7db3014d470471b924e55d6abc7706002af84259e816d3ee3be8d49b0d5"
        "339078da63646266f80f00011a010678da63646266f80f00011a010678da63646266f80f00011a010678da63646266f80f00"
        "011a010678da63646266f80f00011a010678da63646266f80f00011a0106";
    bytes encoded;
    const auto nibble = [](const char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (std::size_t i = 0; i < hex.size(); i += 2)
        encoded.push_back(static_cast<std::uint8_t>(16 * nibble(hex[i]) + nibble(hex[i + 1])));
    CHECK(hex_digest(sha256(encoded)) == "181eeb03a8738e47a5944fdf9a7b27c167d9e83945e9c4cbb2bf69e7c88ddbc1");
    const auto decoded = decode(encoded);
    REQUIRE(decoded.value);
    REQUIRE(decoded.value->blocks.size() == 6);
    for (const auto& value : decoded.value->blocks) CHECK((value.data == bytes{1, 2, 3, 0, 255}));
}
TEST_CASE("course package: decoded total is bounded before any block is inflated") {
    using namespace course_package;
    constexpr std::uint32_t count = 134;
    constexpr std::uint32_t directory_end = 16 + count * 56;
    bytes encoded(directory_end + count, 0);
    const bytes magic = {'M', 'M', 'G', 'C', 'P', 'K', 'G', 0};
    std::copy(magic.begin(), magic.end(), encoded.begin());
    put_u32(encoded, 8, 1);
    put_u32(encoded, 12, count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto kind = i < 2 ? i + 1 : i < 131 ? 3 : i - 127;
        const auto index = kind == 3 ? i - 2 : 0;
        const auto at = 16 + i * 56;
        put_u32(encoded, at, kind);
        put_u32(encoded, at + 4, index);
        put_u32(encoded, at + 8, 1);
        put_u32(encoded, at + 12, directory_end + i);
        put_u32(encoded, at + 16, 1);
        put_u32(encoded, at + 20, max_block_bytes);
    }
    const auto decoded = decode(encoded);
    CHECK(!(decoded.value));
    CHECK(decoded.error == "package: decoded size limit");
}
TEST_CASE("course package: accepts maximum decoded block without dropping bytes") {
    using namespace course_package;
    auto blocks = sample_blocks();
    blocks[2].data = bytes(max_block_bytes, 42);
    const auto encoded = encode(blocks);
    REQUIRE(encoded.value);
    const auto decoded = decode(*encoded.value);
    REQUIRE(decoded.value);
    CHECK(decoded.value->blocks[2].data == blocks[2].data);
}

namespace {
course_package::package snapshot_fixture(const json& vegetation, const json& assignments) {
    using namespace course_package;
    const auto as_bytes = [](const json& value) {
        const auto text = value.dump();
        return bytes(text.begin(), text.end());
    };
    const bytes geometry = as_bytes(json{{"world", json::object()}, {"holes", json::array({json::object()})}});
    bytes terrain = {'T', 'R', 'N', '1', 2, 0, 0, 0, 2, 0, 0, 0};
    const auto coordinates = encode_floats({-0.0f, 0.0f, 2.0f});
    terrain.insert(terrain.end(), coordinates.value->begin(), coordinates.value->end());
    terrain.insert(terrain.end(), {2, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0});
    const bytes plants = as_bytes(vegetation);
    const bytes profile = as_bytes(json{{"species_assignments", assignments}, {"green_stimp_feet", 9.5}});
    bytes physical = geometry;
    physical.insert(physical.end(), terrain.begin(), terrain.end());
    physical.insert(physical.end(), plants.begin(), plants.end());
    const bytes manifest = as_bytes(json{{"schema", "retained-snapshot-2"}, {"course", json::object()},
        {"simulation_dependency_sha256", std::string(64, '0')},
        {"geometry_sha256", hex_digest(sha256(physical))}, {"profile_sha256", hex_digest(sha256(profile))}});
    return {{}, {{section::manifest, 0, manifest}, {section::geometry, 0, geometry},
        {section::terrain, 0, terrain}, {section::vegetation, 0, plants},
        {section::profile, 0, profile}, {section::attribution, 0, as_bytes(json::object())}}};
}
}
TEST_CASE("course package: snapshot restores profiles and explicit species") {
    using namespace course_package;
    const auto source = snapshot_fixture(json{{"world/trees", json::array({json{{"position", {1, 2, 3}}}})}},
        json{{"world/trees", json::array({"beech"})}});
    const auto loaded = decode_snapshot(source, std::string(64, '0'));
    REQUIRE(loaded.value);
    CHECK(loaded.value->world["trees"][0]["species"] == "beech");
    CHECK(loaded.value->course["green_stimp_feet"] == 9.5);
    CHECK(!(decode_snapshot(source, std::string(64, '1')).value));
    auto changed = source;
    changed.blocks[4].data.push_back(' ');
    CHECK(!(decode_snapshot(changed, std::string(64, '0')).value));
    changed = source;
    changed.blocks[1].data.push_back(' ');
    CHECK(!(decode_snapshot(changed, std::string(64, '0')).value));
}
TEST_CASE("course package: snapshot refuses unknown owners and mismatched assignments") {
    using namespace course_package;
    for (const auto& owner : {"world/trees", "hole/0/bushes", "hole/100/trees", "../../trees"}) {
        const auto source = snapshot_fixture(json{{owner, json::array({json::object()})}},
            json{{owner, json::array()}});
        CHECK(!(decode_snapshot(source, std::string(64, '0')).value));
    }
    const auto unknown = snapshot_fixture(json{{"hole/100/trees", json::array()}},
        json{{"hole/100/trees", json::array()}});
    CHECK(!(decode_snapshot(unknown, std::string(64, '0')).value));
}

TEST_CASE("course package: binary terrain refuses malformed lengths and dimensions") {
    using namespace course_package;
    const auto source = snapshot_fixture(json::object(), json::object());
    for (const auto offset : {4u, 8u, 20u, 24u}) {
        auto changed = source;
        put_u32(changed.blocks[2].data, offset, 0xffffffff);
        CHECK(!(decode_snapshot(changed, std::string(64, '0')).value));
    }
    const auto loaded = decode_snapshot(source, std::string(64, '0'));
    REQUIRE(loaded.value);
    CHECK(loaded.value->world["ground"]["heights_cm"] == json::array({{0, 0}, {0, 0}}));
    CHECK(std::signbit(loaded.value->world["ground"]["origin"][0].get<float>()));
}

TEST_CASE("course package: SHA checkpoint survives bounded transaction boundaries") {
    const course_package::bytes data(1000000, 'a');
    picosha2::hash256_one_by_one hash;
    for (std::size_t offset = 0; offset < data.size(); offset += 65536) {
        const auto end = std::min(data.size(), offset + 65536);
        hash.process(data.begin() + offset, data.begin() + end);
        const auto saved = hash.save_state();
        picosha2::hash256_one_by_one restored;
        REQUIRE(restored.restore_state(saved));
        hash = std::move(restored);
    }
    hash.finish();
    CHECK(picosha2::get_hash_hex_string(hash) == course_package::hex_digest(course_package::sha256(data)));
    CHECK(!hash.restore_state({}));
}
