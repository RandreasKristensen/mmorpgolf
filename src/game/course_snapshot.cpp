#include "game/course_snapshot.h"

#include <algorithm>
#include <map>
#include <utility>

namespace course_package {
namespace {
bytes joined(const package& source, const section kind) {
    bytes result;
    for (const auto& block : source.blocks) {
        if (block.kind == kind) result.insert(result.end(), block.data.begin(), block.data.end());
    }
    return result;
}
json document(const bytes& data) {
    return json::parse(data.begin(), data.end(), nullptr, false);
}
parsed<json> terrain_document(const bytes& data) {
    if (data.size() < 24 || !std::equal(data.begin(), data.begin() + 4, "TRN1"))
        return {std::nullopt, "terrain: invalid header"};
    const auto u32 = [&data](const std::size_t at) {
        std::uint32_t value = 0;
        for (unsigned i = 0; i < 4; ++i) value |= static_cast<std::uint32_t>(data[at + i]) << (8 * i);
        return value;
    };
    const auto columns = u32(4), rows = u32(8);
    if (columns < 2 || rows < 2 || columns > max_block_bytes / 8 ||
        static_cast<std::uint64_t>(columns) * rows > max_decoded_bytes / 8 || rows > (data.size() - 24) / 6)
        return {std::nullopt, "terrain: dimension limit"};
    const auto numbers = decode_floats(bytes(data.begin() + 12, data.begin() + 24), 3);
    if (!numbers.value || (*numbers.value)[2] <= 0)
        return {std::nullopt, "terrain: invalid grid coordinates"};
    json heights = json::array();
    std::size_t at = 24;
    for (std::uint32_t row = 0; row < rows; ++row) {
        if (data.size() - at < 4) return {std::nullopt, "terrain: truncated row length"};
        const auto size = u32(at);
        at += 4;
        if (size > data.size() - at || size > max_block_bytes)
            return {std::nullopt, "terrain: invalid row length"};
        const auto deltas = decode_deltas(bytes(data.begin() + at, data.begin() + at + size), columns);
        if (!deltas.value) return {std::nullopt, deltas.error};
        heights.push_back(*deltas.value);
        at += size;
    }
    if (at != data.size()) return {std::nullopt, "terrain: trailing bytes"};
    return {json{{"origin", {(*numbers.value)[0], (*numbers.value)[1]}},
                 {"cell_size", (*numbers.value)[2]}, {"columns", columns}, {"rows", rows},
                 {"heights_cm", std::move(heights)}}, {}};
}

}
parsed<snapshot> decode_snapshot(const package& source, const std::string& simulation_dependency) {
    const auto manifest = document(joined(source, section::manifest));
    if (!manifest.is_object() || manifest.value("schema", json()) != "retained-snapshot-2" ||
        manifest.value("simulation_dependency_sha256", json()) != simulation_dependency)
        return {std::nullopt, "snapshot: incompatible schema/core dependency"};
    bytes physical = joined(source, section::geometry);
    const auto terrain_bytes = joined(source, section::terrain);
    const auto vegetation_bytes = joined(source, section::vegetation);
    const auto profile_bytes = joined(source, section::profile);
    const auto geometry = document(physical);
    const auto terrain = terrain_document(terrain_bytes);
    if (!terrain.value) return {std::nullopt, terrain.error};
    const auto vegetation = document(vegetation_bytes);
    const auto profile = document(profile_bytes);
    physical.insert(physical.end(), terrain_bytes.begin(), terrain_bytes.end());
    physical.insert(physical.end(), vegetation_bytes.begin(), vegetation_bytes.end());
    if (manifest.value("geometry_sha256", json()) != hex_digest(sha256(physical)) ||
        manifest.value("profile_sha256", json()) != hex_digest(sha256(profile_bytes)))
        return {std::nullopt, "snapshot: section digest mismatch"};
    if (!manifest.contains("course") || !manifest["course"].is_object() || !geometry.is_object() ||
        !geometry.contains("world") || !geometry["world"].is_object() ||
        !geometry.contains("holes") || !geometry["holes"].is_array() || !terrain.value->is_object() ||
        !vegetation.is_object() || !profile.is_object() ||
        !profile.contains("species_assignments") || !profile["species_assignments"].is_object())
        return {std::nullopt, "snapshot: invalid section schema"};
    snapshot result;
    result.course = manifest["course"];
    result.world = geometry["world"];
    result.world["ground"] = *terrain.value;
    result.profile = profile;
    for (const auto& hole : geometry["holes"]) {
        if (!hole.is_object()) return {std::nullopt, "snapshot: invalid hole"};
        result.holes.push_back(hole);
    }
    for (const auto* key : {"sky", "air", "green_stimp_feet", "rules", "carts", "weather_seed"}) {
        if (result.course.contains(key)) return {std::nullopt, "snapshot: duplicated profile field"};
        if (profile.contains(key)) result.course[key] = profile[key];
    }
    const auto& assignments = profile["species_assignments"];
    if (assignments.size() != vegetation.size()) return {std::nullopt, "snapshot: assignment count mismatch"};
    // Resolve only the finite expected owner keys; never interpret an arbitrary path.
    std::map<std::string, json*> owners{{"world", &result.world}};
    for (std::size_t i = 0; i < result.holes.size(); ++i)
        owners.emplace("hole/" + std::to_string(i), &result.holes[i]);
    std::size_t restored = 0;
    for (const auto& [name, owner] : owners) {
        for (const auto* kind : {"trees", "bushes"}) {
            const auto key = name + "/" + kind;
            if (!vegetation.contains(key)) continue;
            if (!vegetation[key].is_array() || !assignments.contains(key) || !assignments[key].is_array() ||
                vegetation[key].size() != assignments[key].size() || owner->contains(kind))
                return {std::nullopt, "snapshot: invalid species assignments"};
            json instances = vegetation[key];
            for (std::size_t i = 0; i < instances.size(); ++i) {
                const auto& species = assignments[key][i];
                if (!instances[i].is_object() || instances[i].contains("species") ||
                    (!species.is_null() && !species.is_string()))
                    return {std::nullopt, "snapshot: invalid species assignment"};
                if (!species.is_null()) instances[i]["species"] = species;
            }
            (*owner)[kind] = std::move(instances);
            ++restored;
        }
    }
    if (restored != vegetation.size()) return {std::nullopt, "snapshot: unknown vegetation owner"};
    return {std::move(result), {}};
}
}
