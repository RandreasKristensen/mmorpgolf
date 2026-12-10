#include "renderer/mouse_cursor_overlay.h"

#include "renderer/pixel_icon_draw.h"

#include <cmath>

ui_rect mouse_cursor_box(const render_mouse_cursor& cursor, const overlay_grid& grid) {
    const glm::vec2 cells(static_cast<float>(grid.width), static_cast<float>(grid.height));
    const glm::vec2 pixel = 2.0f / cells;
    // The UI pixel under the mouse, counted from the top left.
    const glm::vec2 under(std::floor((cursor.position.x + 1.0f) * 0.5f * cells.x),
                          std::floor((1.0f - cursor.position.y) * 0.5f * cells.y));
    const float scale = static_cast<float>(cursor.sprite.scale);
    const glm::vec2 hotspot = glm::vec2(cursor.sprite.hotspot) * scale;
    const float left = (under.x - hotspot.x) * pixel.x - 1.0f;
    const float top = 1.0f - (under.y - hotspot.y) * pixel.y;
    const glm::vec2 size = glm::vec2(static_cast<float>(pixel_icon_width(cursor.sprite.icon)),
                                     static_cast<float>(pixel_icon_height(cursor.sprite.icon))) * scale * pixel;
    return rect_from_edges(left, top - size.y, left + size.x, top);
}

void draw_mouse_cursor(overlay_batch& batch, const render_mouse_cursor& cursor) {
    draw_pixel_icon(batch, cursor.sprite.icon, mouse_cursor_box(cursor, batch.grid));
}
