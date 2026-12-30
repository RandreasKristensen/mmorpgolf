#include "core/startup_flow.h"

#include "core/controls_screen.h"
#include "core/menu_controls.h"
#include "core/online_menus.h"
#include "core/settings_flow.h"
#include "game/text_ids.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace {
constexpr std::array<const char*, 6> main_keys{
    text_menu_main_play_offline, text_menu_main_play_online, text_menu_main_quit,
    text_menu_main_settings, text_menu_main_help, text_menu_licences_title};
constexpr std::array<const char*, 7> pause_keys{
    text_menu_pause_resume, text_menu_pause_home, text_menu_pause_main_menu, text_menu_main_quit, text_menu_pause_relief,
    text_menu_main_settings, text_menu_main_help};

startup_menu_screen screen_for_flow(const startup_flow flow) {
    switch (flow) {
    case startup_flow::main: return startup_menu_screen::main;
    case startup_flow::help: return startup_menu_screen::help;
    case startup_flow::licences: return startup_menu_screen::licences;
    case startup_flow::natural_shape_picker: return startup_menu_screen::confirm;
    default: return startup_menu_screen::none;
    }
}

void add_menu_words(render_startup_menu& menu, const text_assets& text,
    const startup_catalog& catalog, const int selection, const bool pause) {
    const std::size_t words = static_cast<std::size_t>(startup_menu_words(pause ? startup_menu_screen::pause : startup_menu_screen::main));
    const std::size_t count = pause ? pause_keys.size() : main_keys.size();
    for (std::size_t i = 0; i < count; ++i) {
        add_tile(menu, lookup_text(text, pause ? pause_keys[i] : main_keys[i]), "", static_cast<int>(i) == selection);
        if (i >= words && i - words < catalog.menu_icons.size()) { menu.tiles.back().icon = catalog.menu_icons[i - words]; }
    }
}
}

bool signed_in(const online_menu_status& online) {
    return online.status == net_status::connected && online.account_id != 0;
}

std::string privacy_hint(const text_assets& text, const online_menu_status& online) {
    std::string address = online.privacy_url.substr(online.privacy_url.find("://") + 3);
    if (!address.empty() && address.back() == '/') { address.pop_back(); }
    std::transform(address.begin(), address.end(), address.begin(),
        [](const char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    return format_text(text, text_menu_privacy_hint, {{"address", address}});
}

startup_menu_result update_startup_menu(startup_flow_state& state, const input_state& input,
    const menu_pointer& pointer, const startup_catalog& catalog, const online_menu_status& online) {
    startup_menu_result result;
    state.clock_seconds = online.clock_seconds;
    if (is_online_flow(state.flow)) {
        update_online_menu(state, input, pointer, catalog, online, result);
        return result;
    }
    if (state.flow == startup_flow::settings) {
        if (update_settings_flow(state, input, pointer, catalog, online, result)) { return_to_main_menu(state); }
        return result;
    }
    if (input.escape.pressed) {
        if (state.flow != startup_flow::main &&
            !(state.flow == startup_flow::natural_shape_picker && state.picking_for_play == play_mode::online)) {
            result.sounds.push_back(ui_sound::back);
            return_to_main_menu(state);
        }
        return result;
    }
    if (state.flow == startup_flow::help) {
        update_controls_tab(state, input, pointer, result.sounds);
        return result;
    }
    if (state.flow == startup_flow::licences) {
        const int pages = static_cast<int>(catalog.licence_pages.size());
        if (pages > 0) {
            if (input.key_q.pressed) { state.licence_page = (state.licence_page + pages - 1) % pages; }
            if (input.key_e.pressed) { state.licence_page = (state.licence_page + 1) % pages; }
        }
    }
    const int count = state.flow == startup_flow::main ? static_cast<int>(main_keys.size())
        : state.flow == startup_flow::licences || state.flow == startup_flow::natural_shape_picker ? 3 : 0;
    const int hit = select_with_input(screen_for_flow(state.flow), 1, state.selection, count, input, pointer, result.sounds);
    if (!(input.enter.pressed || input.space.pressed || hit >= 0) || count == 0) { return result; }
    result.sounds.push_back(ui_sound::select);
    if (state.flow == startup_flow::main) {
        switch (static_cast<main_menu_item>(state.selection)) {
        case main_menu_item::play_offline:
            result.action = startup_action::start_course; result.course.id = online_hub_course; break;
        case main_menu_item::play_online: open_play_online(state, online, result); break;
        case main_menu_item::quit: result.action = startup_action::quit; break;
        case main_menu_item::settings:
            open_screen(state, startup_flow::settings); state.settings_view = settings_view{}; break;
        case main_menu_item::help: open_screen(state, startup_flow::help); open_controls(state); break;
        case main_menu_item::licences: open_screen(state, startup_flow::licences); state.selection = 2; break;
        }
    } else if (state.flow == startup_flow::licences) {
        const int pages = static_cast<int>(catalog.licence_pages.size());
        if (state.selection == 2) { return_to_main_menu(state); }
        else if (pages > 0) { state.licence_page = (state.licence_page + (state.selection == 0 ? pages - 1 : 1)) % pages; }
    } else if (state.flow == startup_flow::natural_shape_picker) {
        result.action = startup_action::start_course;
        result.course = state.picking_for_course;
        result.play = state.picking_for_play;
        result.natural = natural_shape_from_index(state.selection);
    }
    return result;
}

void open_natural_shape_picker(startup_flow_state& state, const course_definition& course, const play_mode play) {
    open_screen(state, startup_flow::natural_shape_picker);
    state.selection = natural_shape_index(natural_shape::neutral);
    state.picking_for_course = course;
    state.picking_for_play = play;
}
void enter_playing(startup_flow_state& state) { state.flow = startup_flow::playing; }
void enter_touring(startup_flow_state& state) { state.flow = startup_flow::touring; }
void return_to_main_menu(startup_flow_state& state) {
    settings_values settings = std::move(state.settings);
    std::string music_folder = std::move(state.music_folder);
    const controls_played played = state.played;
    state = startup_flow_state{};
    state.played = played;
    state.settings = std::move(settings);
    state.music_folder = std::move(music_folder);
}
void open_online_login(startup_flow_state& state) { open_screen(state, startup_flow::online_login); }
bool wants_text_input(const startup_flow_state& state) {
    return state.flow == startup_flow::name_entry || state.flow == startup_flow::link_code_entry ||
        ((state.flow == startup_flow::settings || (state.pause_active && state.pause_settings)) &&
            !state.settings_controls && state.account_code == account_code_kind::none);
}
void open_pause_menu(startup_flow_state& state) {
    state.pause_active = true; state.pause_selection = 0; state.pause_settings = false; state.pause_controls = false;
}
pause_menu_result update_pause_menu(startup_flow_state& state, const input_state& input,
    const menu_pointer& pointer, const startup_catalog& catalog, const online_menu_status& online) {
    pause_menu_result result;
    if (state.pause_settings) {
        startup_menu_result settings;
        state.pause_settings = !update_settings_flow(state, input, pointer, catalog, online, settings);
        result.settings_changed = settings.settings_changed;
        result.settings_action = settings.settings_action;
        result.requests = std::move(settings.requests);
        result.sounds = std::move(settings.sounds);
        return result;
    }
    if (state.pause_controls) {
        if (input.escape.pressed) { state.pause_controls = false; result.sounds.push_back(ui_sound::back); }
        else { update_controls_tab(state, input, pointer, result.sounds); }
        return result;
    }
    if (input.escape.pressed) { result.sounds.push_back(ui_sound::back); state.pause_active = false; return result; }
    const int hit = select_with_input(startup_menu_screen::pause, 1, state.pause_selection,
                                      static_cast<int>(pause_keys.size()), input, pointer, result.sounds);
    if (input.enter.pressed || input.space.pressed || hit >= 0) {
        result.sounds.push_back(ui_sound::select);
        if (state.pause_selection == 5) {
            state.pause_settings = true; state.settings_view = settings_view{};
        } else if (state.pause_selection == 6) {
            state.pause_controls = true; open_controls(state);
        } else {
            result.home = state.pause_selection == 1;
            result.main_menu = state.pause_selection == 2;
            result.quit = state.pause_selection == 3;
            result.relief = state.pause_selection == 4;
            state.pause_active = false;
        }
    }
    return result;
}

render_startup_menu make_startup_menu_render_data(const startup_flow_state& state, const startup_catalog& catalog,
    const text_assets& text, const online_menu_status& online) {
    render_startup_menu menu;
    if (is_online_flow(state.flow)) { make_online_menu_render_data(state, catalog, text, online, menu); return menu; }
    if (state.flow == startup_flow::settings) { return render_settings_flow(state, catalog, text, online); }
    if (state.flow == startup_flow::help) { return make_controls_render_data(state, text); }
    menu.screen = screen_for_flow(state.flow);
    if (!state.message_key.empty()) { set_message(menu, lookup_text(text, state.message_key.c_str()), message_severity::error); }
    switch (state.flow) {
    case startup_flow::main:
        add_menu_words(menu, text, catalog, state.selection, false);
        break;
    case startup_flow::licences:
        menu.title = lookup_text(text, text_menu_licences_title);
        if (!catalog.licence_pages.empty()) {
            menu.body = catalog.licence_pages[static_cast<std::size_t>(std::clamp(state.licence_page, 0, static_cast<int>(catalog.licence_pages.size()) - 1))];
        }
        add_tile(menu, lookup_text(text, "menu.licences.previous"), "", state.selection == 0);
        add_tile(menu, lookup_text(text, "menu.licences.next"), "", state.selection == 1);
        add_tile(menu, lookup_text(text, text_menu_settings_back), "", state.selection == 2);
        break;
    case startup_flow::natural_shape_picker: {
        menu.title = lookup_text(text, text_menu_natural_shape_title);
        menu.subtitle = lookup_text(text, text_menu_natural_shape_subtitle);
        const std::array<const char*, 3> titles{text_menu_natural_shape_draw, text_menu_natural_shape_neutral, text_menu_natural_shape_fade};
        const std::array<const char*, 3> hints{text_menu_natural_shape_draw_hint, text_menu_natural_shape_neutral_hint, text_menu_natural_shape_fade_hint};
        for (std::size_t i = 0; i < titles.size(); ++i) {
            add_tile(menu, lookup_text(text, titles[i]), lookup_text(text, hints[i]), static_cast<int>(i) == state.selection);
        }
        break;
    }
    default: break;
    }
    return menu;
}
render_startup_menu make_pause_menu_render_data(const startup_flow_state& state, const text_assets& text,
    const startup_catalog& catalog, const online_menu_status& online) {
    if (state.pause_settings) { return render_settings_flow(state, catalog, text, online); }
    if (state.pause_controls) { return make_controls_render_data(state, text); }
    render_startup_menu menu;
    menu.screen = startup_menu_screen::pause;
    add_menu_words(menu, text, catalog, state.pause_selection, true);
    return menu;
}
