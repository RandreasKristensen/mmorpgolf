#include "core/effect_shelf_frame.h"

#include "game/effect_shelf.h"
#include "game/effect_text.h"
#include "game/mode_dispatch.h"
#include "game/text_ids.h"

#include <utility>

namespace {
// A square that stands as long as what it says holds: no seconds, nothing it changes.
render_effect_square standing_square(const text_assets& text, const char* icon, const char* name, const char* description) {
    render_effect_square shown;
    shown.icon = icon;
    shown.name = lookup_text(text, name);
    if (description != nullptr) {
        shown.description = lookup_text(text, description);
    }
    return shown;
}

const char* bag_icon(const bag_where where) {
    switch (where) {
    case bag_where::on_cart:
        return "bag_cart";
    case bag_where::on_back:
        return "bag_back";
    case bag_where::on_ground:
        return "bag_ground";
    }
    return "bag_ground";
}

const char* bag_name(const bag_where where) {
    switch (where) {
    case bag_where::on_cart:
        return text_hud_status_bag_cart;
    case bag_where::on_back:
        return text_hud_status_bag_back;
    case bag_where::on_ground:
        return text_hud_status_bag_ground;
    }
    return text_hud_status_bag_ground;
}
}

void add_effect_shelf(render_data& data, const game_state& game, const text_assets& text) {
    // The standing squares first, so a full shelf hides effects behind its
    // `+N`, never them: offline play (its progress is kept apart), and where
    // my bag is once a course has started.
    if (!is_online(game)) {
        data.effect_squares.push_back(standing_square(text, "offline", text_hud_status_offline, text_hud_status_offline_description));
    }
    if (course_started(game)) {
        data.effect_squares.push_back(standing_square(text, bag_icon(game.bag.where), bag_name(game.bag.where), nullptr));
    }
    for (const effect_square& square : effect_shelf(current_effects(game), game.items, game.event_effects, shot_unix_ms(game))) {
        render_effect_square shown;
        shown.icon = square.icon;
        shown.harmful = square.harmful;
        if (square.seconds_left) {
            shown.seconds = effect_seconds_text(text, *square.seconds_left);
        }
        shown.name = lookup_text(text, square.name.c_str());
        if (!square.description.empty()) {
            shown.description = lookup_text(text, square.description.c_str());
        }
        for (const item_effect& effect : square.effects) {
            shown.changes.push_back(effect_change_text(text, effect));
        }
        data.effect_squares.push_back(std::move(shown));
    }
}
