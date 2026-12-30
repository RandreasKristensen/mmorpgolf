#include "core/settings_flow.h"

#include "core/controls_screen.h"
#include "core/menu_controls.h"
#include "core/settings_menu.h"
#include "game/text_ids.h"

namespace {
// What the Account tab's code screen shows and asks the server for.
struct account_code_source {
    const std::string& code;
    online_request_type request;
    const char* reducer;
};

account_code_source code_source(const account_code_kind kind, const online_menu_status& online) {
    if (kind == account_code_kind::support) {
        return {online.support_code, online_request_type::create_support_code, "create_support_code"};
    }
    return {online.link_code, online_request_type::create_link_code, "create_link_code"};
}

std::vector<const char*> account_keys(const online_menu_status& online) {
    std::vector<const char*> keys;
    if (signed_in(online)) {
        if (!online.guest) {
            keys.push_back(text_menu_main_link_login);
            keys.push_back(text_menu_main_support_code);
        }
    } else if (online.available) {
        keys.push_back("menu.settings.account.sign_in");
    }
    if (!online.privacy_url.empty()) { keys.push_back(text_menu_privacy); }
    if (signed_in(online)) { keys.push_back(text_menu_main_sign_out); }
    keys.push_back(text_menu_settings_back);
    return keys;
}

void add_account_search(std::vector<setting_definition>& definitions, const online_menu_status& online) {
    for (const char* key : account_keys(online)) {
        if (std::string(key) == text_menu_settings_back) { continue; }
        setting_definition definition;
        definition.id = key; definition.label_key = key; definition.action = key;
        definition.value_key = "menu.settings.open";
        definition.max = 1; definition.step = 1; definition.tab = "account";
        definitions.push_back(definition);
    }
}

void settings_action(startup_flow_state& state, const std::string& action,
    const online_menu_status& online, startup_menu_result& result) {
    if (action == text_menu_main_link_login || action == text_menu_main_support_code) {
        state.settings_view.tab = 4; state.settings_view.search.clear(); state.settings_view.search_active = false;
        state.account_code = action == text_menu_main_link_login ? account_code_kind::link : account_code_kind::support;
        state.waiting = false; state.message_key.clear(); state.settings_view.selection = 0;
        const account_code_source source = code_source(state.account_code, online);
        if (source.code.empty()) { result.requests.push_back({source.request, {}}); state.waiting = true; }
    } else if (action == text_menu_main_sign_out) { result.requests.push_back({online_request_type::sign_out, {}}); }
    else if (action == "menu.settings.account.sign_in") { result.requests.push_back({online_request_type::begin_login, {}}); }
    else if (action == text_menu_privacy) { result.settings_action = setting_action_open_privacy; }
    else if (action == setting_action_show_controls) { state.settings_controls = true; open_controls(state); }
    else { result.settings_action = action; }
}
}

bool update_settings_flow(startup_flow_state& state, const input_state& input, const menu_pointer& pointer,
    const startup_catalog& catalog, const online_menu_status& online, startup_menu_result& result) {
    if (state.settings_controls) {
        if (input.escape.pressed) { state.settings_controls = false; result.sounds.push_back(ui_sound::back); }
        else { update_controls_tab(state, input, pointer, result.sounds); }
        return false;
    }
    if (update_settings_tab(state.settings_view, input, pointer, result.sounds)) {
        state.account_code = account_code_kind::none; state.message_key.clear(); return false;
    }
    if (state.settings_view.tab < 4 || state.settings_view.search_active ||
        !state.settings_view.search.empty() || !input.text_typed.empty()) {
        auto definitions = catalog.settings;
        auto labels = catalog.setting_labels;
        const auto before = definitions.size();
        add_account_search(definitions, online);
        for (std::size_t i = before; i < definitions.size(); ++i) {
            const auto found = catalog.account_labels.find(definitions[i].label_key);
            labels.push_back(found != catalog.account_labels.end() ? found->second : definitions[i].label_key);
        }
        const auto settings = update_settings_menu(state.settings_view, state.settings, definitions,
            labels, input, pointer, result.sounds);
        result.settings_changed = settings.changed;
        settings_action(state, settings.action, online, result);
        return settings.back;
    }
    const bool showing_code = state.account_code != account_code_kind::none;
    if (input.escape.pressed) {
        result.sounds.push_back(ui_sound::back);
        if (showing_code) { state.account_code = account_code_kind::none; return false; }
        return true;
    }
    if (showing_code) {
        const account_code_source source = code_source(state.account_code, online);
        for (const auto& failure : online.reducer_failures) {
            if (failure.reducer == source.reducer) {
                state.message_key = online_error_text_key(failure.error); state.waiting = false;
            }
        }
        if (!source.code.empty()) { state.waiting = false; }
        if (signed_in(online) && source.code.empty() && !state.waiting && state.message_key.empty()) {
            result.requests.push_back({source.request, {}}); state.waiting = true;
        }
    }
    const auto keys = showing_code ? std::vector<const char*>{text_menu_link_code_done} : account_keys(online);
    const int hit = select_with_input(startup_menu_screen::account, 1, state.settings_view.selection,
        static_cast<int>(keys.size()), input, pointer, result.sounds);
    if (!(input.enter.pressed || input.space.pressed || hit >= 0)) { return false; }
    result.sounds.push_back(ui_sound::select);
    if (showing_code) { state.account_code = account_code_kind::none; state.settings_view.selection = 0; return false; }
    const std::string key = keys[static_cast<std::size_t>(state.settings_view.selection)];
    if (key == text_menu_settings_back) { return true; }
    settings_action(state, key, online, result);
    return false;
}

render_startup_menu render_settings_flow(const startup_flow_state& state, const startup_catalog& catalog,
    const text_assets& text, const online_menu_status& online) {
    if (state.settings_controls) { return make_controls_render_data(state, text); }
    if (state.settings_view.tab < 4 || state.settings_view.search_active || !state.settings_view.search.empty()) {
        auto definitions = catalog.settings;
        add_account_search(definitions, online);
        return make_settings_menu_render_data(state.settings_view, state.settings, definitions, text, state.music_folder);
    }
    const bool showing_code = state.account_code != account_code_kind::none;
    render_startup_menu menu;
    menu.screen = startup_menu_screen::account; menu.title = lookup_text(text, text_menu_settings_title);
    add_settings_tabs(menu, text, state.settings_view.tab);
    if (!state.message_key.empty()) { set_message(menu, lookup_text(text, state.message_key.c_str()), message_severity::error); }
    else if (showing_code) {
        menu.code = code_source(state.account_code, online).code;
        if (!menu.code.empty()) {
            set_message(menu, state.account_code == account_code_kind::link
                ? format_text(text, text_menu_link_code_expires, {{"minutes", std::to_string(online.link_code_minutes_left)}})
                : format_text(text, text_menu_support_code_expires, {{"hours", std::to_string(online.support_code_hours_left)}}),
                message_severity::status);
        } else { set_message(menu, lookup_text(text, text_menu_link_code_waiting), message_severity::status); }
    } else if (signed_in(online)) {
        set_message(menu, online.name.empty() ? lookup_text(text, text_menu_main_signed_in_unnamed)
            : format_text(text, text_menu_main_signed_in, {{"name", online.name}}), message_severity::status);
    } else if (online.status == net_status::waiting_for_browser) {
        set_message(menu, lookup_text(text, text_menu_login_browser), message_severity::status);
    } else if (!online.failure_id.empty() && online.failure_id != net_failure_no_stored_sign_in) {
        set_message(menu, lookup_text(text, online_error_text_key(online.failure_id).c_str()), message_severity::error);
    }
    const auto keys = showing_code ? std::vector<const char*>{text_menu_link_code_done} : account_keys(online);
    for (std::size_t i = 0; i < keys.size(); ++i) {
        const bool privacy = std::string(keys[i]) == text_menu_privacy;
        add_tile(menu, lookup_text(text, keys[i]), privacy ? privacy_hint(text, online) : "", static_cast<int>(i) == state.settings_view.selection);
    }
    return menu;
}
