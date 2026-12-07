#include "game/club_save.h"

#include <set>

std::optional<club_holdings> parse_club_holdings(const json& value) {
    if (!value.is_object() || !value.contains("carried")) { return std::nullopt; }
    const json* left = json_array(value, "left");
    if (!left || left->size() > golf_bag_club_limit) { return std::nullopt; }
    club_holdings clubs;
    std::set<std::string> ids;
    const auto& carried = value.at("carried");
    if (!carried.is_null()) {
        const auto* list = json_array(carried, "ids");
        const auto selected = json_int(carried, "selected");
        if (!list || list->size() > 3 || !selected || *selected < 0 ||
            (!list->empty() && static_cast<std::size_t>(*selected) >= list->size()) ||
            (list->empty() && *selected != 0)) { return std::nullopt; }
        club_inventory inventory;
        for (const auto& entry : *list) {
            if (!entry.is_string()) { return std::nullopt; }
            const auto id = entry.get<std::string>();
            if (id.empty() || !ids.insert(id).second) { return std::nullopt; }
            inventory.carried.push_back(id);
        }
        inventory.selected = static_cast<std::size_t>(*selected);
        clubs.carried = inventory;
    }
    for (const auto& entry : *left) {
        const auto club = json_string(entry, "club");
        const auto place = json_string(entry, "place");
        const auto position = json_vec3(entry, "position");
        const auto yaw = json_float(entry, "yaw");
        if (!club || club->empty() || !place || place->empty() || !position || !yaw || !ids.insert(*club).second) {
            return std::nullopt;
        }
        clubs.left.push_back({*club, *place, *position, *yaw});
    }
    if (ids.size() > golf_bag_club_limit) { return std::nullopt; }
    return clubs;
}

json club_holdings_to_json(const club_holdings& clubs) {
    json value = {{"carried", nullptr}, {"left", json::array()}};
    if (clubs.carried) {
        value["carried"] = {{"ids", clubs.carried->carried}, {"selected", clubs.carried->selected}};
    }
    for (const auto& club : clubs.left) {
        value["left"].push_back({{"club", club.club_id}, {"place", club.place_id},
            {"position", {club.position.x, club.position.y, club.position.z}}, {"yaw", club.yaw}});
    }
    return value;
}
