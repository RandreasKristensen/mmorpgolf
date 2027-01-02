#include "game/course_package_loader.h"
#include "game/course_snapshot.h"
#include "game/course_loader.h"
#include "game/course_world_loader.h"
#include "game/hole_loader.h"
#include <utility>
#include "game/bmp_layout.h"

namespace {
parsed<course_package::bytes> render_asset(const json& profile, const char* role) {
    const auto assets = json_object(profile, "render_assets");
    const auto asset = assets ? json_object(*assets, role) : nullptr;
    if (!asset || asset->size() != 4 || json_string(*asset, "format") != "bmp") return {std::nullopt, "render_assets: missing BMP"};
    const auto count = json_uint32(*asset, "bytes");
    const auto hex = json_string(*asset, "hex");
    const auto digest = json_string(*asset, "sha256");
    if (!count || *count < 54 || *count > course_package::max_block_bytes || !hex || hex->size() != 2 * *count || !digest)
        return {std::nullopt, "render_assets: invalid byte count/digest"};
    const auto digit = [](char value) -> int {
        return value >= '0' && value <= '9' ? value - '0' : value >= 'a' && value <= 'f' ? value - 'a' + 10 : -1;
    };
    course_package::bytes data(*count);
    for (std::size_t index = 0; index < data.size(); ++index) {
        const auto high = digit((*hex)[index * 2]), low = digit((*hex)[index * 2 + 1]);
        if (high < 0 || low < 0) return {std::nullopt, "render_assets: invalid hex"};
        data[index] = static_cast<std::uint8_t>(high * 16 + low);
    }
    if (course_package::hex_digest(course_package::sha256(data)) != *digest) return {std::nullopt, "render_assets: digest mismatch"};
    if (!parse_bmp_layout(std::string_view(reinterpret_cast<const char*>(data.data()), data.size())))
        return {std::nullopt, "render_assets: malformed BMP"};
    return {std::move(data), {}};
}
}

parsed<course_outline_package> parse_course_outline(const course_package::bytes& encoded, const course_definition& course) {
    const auto directory = course_package::inspect_directory(encoded, encoded.size());
    if (!directory.value) return {std::nullopt, directory.error};
    course_package::bytes geometry;
    for (const auto& entry : *directory.value) {
        if (entry.kind != course_package::section::geometry) continue;
        const auto block = course_package::decode_block(entry, course_package::bytes(encoded.begin() + entry.offset,
            encoded.begin() + entry.offset + entry.compressed_size));
        if (!block.value) return {std::nullopt, block.error};
        geometry.insert(geometry.end(), block.value->data.begin(), block.value->data.end());
    }
    const auto root = json::parse(geometry.begin(), geometry.end(), nullptr, false);
    const auto world = root.is_object() ? json_object(root, "world") : nullptr;
    const auto documents = root.is_object() ? json_array(root, "holes") : nullptr;
    if (!world || !documents || documents->size() != course.holes.size())
        return {std::nullopt, "course package: invalid geometry"};
    auto starts = parse_hole_starts(*world, course);
    if (!starts.value) return {std::nullopt, starts.error};
    course_outline_package outline;
    outline.hole_starts = std::move(*starts.value);
    for (const auto& document : *documents) {
        auto hole = parse_hole(document);
        if (!hole.value) return {std::nullopt, hole.error};
        outline.holes.push_back(std::move(*hole.value));
    }
    return {std::move(outline), {}};
}

parsed<loaded_course_package> parse_course_package(const course_package::bytes& encoded,
    const std::string& revision, const std::string& dependency, const course_definition* presentation) {
    const auto package = course_package::decode(encoded);
    if (!package.value) return {std::nullopt, package.error};
    if (course_package::hex_digest(package.value->revision) != revision)
        return {std::nullopt, "course package: revision mismatch"};
    return parse_course_sections(*package.value, dependency, presentation);
}

parsed<loaded_course_package> parse_course_sections(const course_package::package& source,
    const std::string& dependency, const course_definition* presentation) {
    const auto snapshot = course_package::decode_snapshot(source, dependency);
    if (!snapshot.value) return {std::nullopt, snapshot.error};
    auto definition = parse_course_from_text(snapshot.value->course.dump());
    if (!definition.value || definition.value->holes.size() != snapshot.value->holes.size() ||
        (presentation && (definition.value->id != presentation->id || presentation->holes.size() != definition.value->holes.size())))
        return {std::nullopt, "course package: manifest mismatch"};
    auto world = parse_world(snapshot.value->world, presentation ? presentation : &*definition.value);
    if (!world.value) return {std::nullopt, world.error};
    loaded_course_package result;
    result.manifest = snapshot.value->course.dump();
    course_package::bytes profile;
    for (const auto& block : source.blocks) if (block.kind == course_package::section::profile)
        profile.insert(profile.end(), block.data.begin(), block.data.end());
    const auto profile_digest = course_package::hex_digest(course_package::sha256(profile));
    if (presentation && !presentation->profile_digest.empty() && presentation->profile_digest != profile_digest)
        return {std::nullopt, "course package: profile mismatch"};
    const auto assets = json_object(snapshot.value->profile, "render_assets");
    if (!assets || assets->size() != 2) return {std::nullopt, "render_assets: expected sky and land"};
    for (const auto* role : {"sky", "land"}) {
        auto asset = render_asset(snapshot.value->profile, role);
        if (!asset.value) return {std::nullopt, asset.error};
        result.render_assets.emplace(role, std::move(*asset.value));
    }
    definition.value->profile_digest = profile_digest;
    definition.value->simulation_dependency = dependency;
    result.course = std::move(*definition.value);
    result.world = std::move(*world.value);
    for (const auto& document : snapshot.value->holes) {
        auto hole = parse_hole(document);
        if (!hole.value) return {std::nullopt, hole.error};
        result.holes.push_back(std::move(*hole.value));
    }
    return {std::move(result), {}};
}
