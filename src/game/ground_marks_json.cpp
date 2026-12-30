#include "game/ground_marks_json.h"

#include <optional>

namespace {
std::optional<glm::vec3> vec3_of(const json& entry, const char* key) {
    return json_vec3(entry, key);
}

std::optional<std::int64_t> json_int64(const json& entry, const char* key) {
    const auto found = entry.find(key);
    return found != entry.end() ? ::json_int64(*found) : std::nullopt;
}

std::optional<std::uint64_t> json_uint64(const json& entry, const char* key) {
    const std::optional<std::int64_t> value = json_int64(entry, key);
    return value && *value >= 0 ? std::optional<std::uint64_t>(static_cast<std::uint64_t>(*value)) : std::nullopt;
}

std::optional<terrain_material> material_of(const int index) {
    return index >= 0 && static_cast<std::size_t>(index) < terrain_material_count
        ? std::optional<terrain_material>(static_cast<terrain_material>(index))
        : std::nullopt;
}

json vec3_json(const glm::vec3& value) {
    return json::array({value.x, value.y, value.z});
}

std::optional<ground_mark> mark_from_json(const json& entry) {
    const std::optional<std::uint64_t> id = json_uint64(entry, "id");
    const std::optional<int> kind = json_int(entry, "kind");
    const std::optional<int> ground = json_int(entry, "ground");
    const std::optional<glm::vec3> centre = vec3_of(entry, "centre");
    const std::optional<float> yaw = json_float(entry, "yaw");
    const std::optional<float> length = json_float(entry, "length");
    const std::optional<float> width = json_float(entry, "width");
    const std::optional<float> depth = json_float(entry, "depth");
    const std::optional<std::int64_t> made = json_int64(entry, "made_at_ms");
    const std::optional<std::int64_t> expires = json_int64(entry, "expires_at_ms");
    const std::optional<mark_kind> known = kind ? mark_kind_from_index(*kind) : std::nullopt;
    const std::optional<terrain_material> material = ground ? material_of(*ground) : std::nullopt;
    if (!id || !known || !material || !centre || !yaw || !length || !width || !depth || !made || !expires) {
        return std::nullopt;
    }
    return ground_mark{*id, *known, *material, *centre, *yaw, *length, *width, *depth, *made, *expires, 0,
                       json_bool(entry, "torn").value_or(false)};
}

std::optional<turf_piece> piece_from_json(const json& entry) {
    const std::optional<std::uint64_t> id = json_uint64(entry, "id");
    const std::optional<glm::vec3> from = vec3_of(entry, "from");
    const std::optional<glm::vec3> position = vec3_of(entry, "position");
    const std::optional<float> yaw = json_float(entry, "yaw");
    const std::optional<float> length = json_float(entry, "length");
    const std::optional<float> width = json_float(entry, "width");
    const std::optional<bool> whole = json_bool(entry, "whole");
    const std::optional<std::int64_t> made = json_int64(entry, "made_at_ms");
    const std::optional<std::int64_t> expires = json_int64(entry, "expires_at_ms");
    if (!id || !from || !position || !yaw || !length || !width || !whole || !made || !expires) {
        return std::nullopt;
    }
    return turf_piece{*id, *from, *position, *yaw, *length, *width, *whole, *made, *expires, 0};
}
}

std::map<std::string, place_marks> place_marks_from_json(const json& root) {
    std::map<std::string, place_marks> places;
    const json* entries = json_array(root, "ground_marks");
    if (entries == nullptr) {
        return places;
    }
    for (const json& entry : *entries) {
        const std::optional<std::string> place = entry.is_object() ? json_string(entry, "place") : std::nullopt;
        if (!place) {
            continue;
        }
        place_marks marks;
        marks.next_id = json_uint64(entry, "next_id").value_or(1);
        if (const json* list = json_array(entry, "marks")) {
            for (const json& item : *list) {
                if (std::optional<ground_mark> mark = item.is_object() ? mark_from_json(item) : std::nullopt) {
                    marks.marks.push_back(*mark);
                }
            }
        }
        if (const json* list = json_array(entry, "pieces")) {
            for (const json& item : *list) {
                if (std::optional<turf_piece> piece = item.is_object() ? piece_from_json(item) : std::nullopt) {
                    marks.pieces.push_back(*piece);
                }
            }
        }
        places[*place] = std::move(marks);
    }
    return places;
}

json place_marks_to_json(const std::map<std::string, place_marks>& places) {
    json entries = json::array();
    for (const auto& [place, marks] : places) {
        if (marks.marks.empty() && marks.pieces.empty()) {
            continue;
        }
        json list = json::array();
        for (const ground_mark& mark : marks.marks) {
            list.push_back(json{{"id", mark.id},
                                {"kind", static_cast<int>(mark.kind)},
                                {"ground", static_cast<int>(mark.ground)},
                                {"centre", vec3_json(mark.centre)},
                                {"yaw", mark.yaw},
                                {"length", mark.length},
                                {"width", mark.width},
                                {"depth", mark.depth},
                                {"made_at_ms", mark.made_at_ms},
                                {"expires_at_ms", mark.expires_at_ms},
                                {"torn", mark.torn}});
        }
        json pieces = json::array();
        for (const turf_piece& piece : marks.pieces) {
            pieces.push_back(json{{"id", piece.id},
                                  {"from", vec3_json(piece.from)},
                                  {"position", vec3_json(piece.position)},
                                  {"yaw", piece.yaw},
                                  {"length", piece.length},
                                  {"width", piece.width},
                                  {"whole", piece.whole},
                                  {"made_at_ms", piece.made_at_ms},
                                  {"expires_at_ms", piece.expires_at_ms}});
        }
        entries.push_back(json{{"place", place}, {"next_id", marks.next_id}, {"marks", list}, {"pieces", pieces}});
    }
    return entries;
}
