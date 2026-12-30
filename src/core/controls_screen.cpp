#include "core/controls_screen.h"

#include "game/text_ids.h"

void note_controls_played(controls_played& played, const input_device used, const input_state& keys) {
    if (used == input_device::pad) {
        played.last = controls_scheme::controller;
        return;
    }
    if (keys.touchpad_travel != glm::vec2(0.0f)) {
        played.pointer = controls_scheme::touchpad;
    } else if (keys.wheel_steps != 0 || keys.mouse_middle.pressed) {
        played.pointer = controls_scheme::mouse;
    }
    played.last = played.pointer;
}

void open_controls(startup_flow_state& state) { state.controls_tab = state.played.last; }

void update_controls_tab(startup_flow_state& state, const input_state& input, const menu_pointer& pointer,
                         std::vector<ui_sound>& sounds) {
    const int now = static_cast<int>(state.controls_tab);
    const int clicked = pointer.click ? startup_tab_at(controls_scheme_count, *pointer.click) : -1;
    const int tab = clicked >= 0 ? clicked
        : (now + controls_scheme_count + (input.key_e.pressed ? 1 : 0) - (input.key_q.pressed ? 1 : 0)) % controls_scheme_count;
    if (tab == now) { return; }
    state.controls_tab = static_cast<controls_scheme>(tab);
    sounds.push_back(ui_sound::move);
}

render_startup_menu make_controls_render_data(const startup_flow_state& state, const text_assets& text) {
    render_startup_menu menu;
    menu.screen = startup_menu_screen::help;
    menu.title = lookup_text(text, text_menu_help_title);
    for (int i = 0; i < controls_scheme_count; ++i) {
        menu.tabs.push_back(lookup_text(text, controls_tab_text(static_cast<controls_scheme>(i))));
    }
    menu.selected_tab = static_cast<int>(state.controls_tab);
    return menu;
}
