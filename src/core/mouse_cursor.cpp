#include "core/mouse_cursor.h"

#include "renderer/menu_overlay.h"

std::optional<render_mouse_cursor> mouse_cursor_for(const cursor_art& art, const settings_values& values,
                                                    const std::vector<setting_definition>& definitions, const render_data& data,
                                                    const std::optional<glm::vec2>& mouse) {
    if (!mouse) {
        return std::nullopt;
    }
    // load_game_content refuses settings without the cursor's two.
    const int size = setting_step_index(values, *find_setting(definitions, setting_cursor_size));
    const int colour = setting_step_index(values, *find_setting(definitions, setting_cursor_colour));
    const bool clickable = data.mouse_on_clickable || startup_menu_clickable_at(data.startup_menu, *mouse);
    return render_mouse_cursor{*mouse, coloured_cursor(art, size, colour, clickable ? cursor_kind::hand : cursor_kind::pointer)};
}
