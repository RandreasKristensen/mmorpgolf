#include "doctest.h"

#include "core/render_frame.h"
#include "game/address_play.h"
#include "game/text_assets.h"
#include "physics/vector_math.h"
#include "renderer/hud_overlay.h"
#include "renderer/osd_overlay.h"
#include "renderer/swing_dial.h"

#include "test_support.h"

#include <cmath>
#include <algorithm>
#include <set>
#include <utility>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/trigonometric.hpp>

namespace {
render_data frame_for(const game_state& state) {
    static const text_assets text = *load_text_assets(asset_root());
    return make_render_data(state, text, shipped_content().skills, render_meshes{}, test_props(), 60.0f, true);
}

glm::mat4 view_proj_of(const render_data& data, const float aspect) {
    const glm::mat4 view = glm::lookAt(data.camera_position, data.camera_target, world_up);
    return glm::perspective(glm::radians(data.camera_fov_degrees), aspect, 0.05f, 2000.0f) * view;
}

// At address in the target view with the 7-iron, the face opened `face_degrees`.
game_state addressing(const handedness hand, const float face_degrees) {
    game_state state = started_hole();
    state.hand = hand;
    while (state.clubs[state.selected_club].label != "7I") {
        state.selected_club += 1;
    }
    enter_addressing(state);
    CHECK(state.mode == game_mode::addressing);
    state.address.setup.face_open = glm::radians(face_degrees);
    refresh_shot_preview(state);
    return state;
}

constexpr float aspects[] = {4.0f / 3.0f, 16.0f / 9.0f, 21.0f / 9.0f};
}

TEST_CASE("in the target view the start line is in view from the ball, fading out where it ends") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        const game_state state = addressing(hand, 0.0f);
        const render_data data = frame_for(state);
        REQUIRE(data.osd_line.size() > 2U);
        for (const float aspect : aspects) {
            const glm::mat4 view_proj = view_proj_of(data, aspect);
            // The ball is just under the picture; where the line ends is in it.
            const std::optional<glm::vec2> end = project_to_screen(view_proj, data.osd_line.back());
            REQUIRE(end.has_value());
            CHECK(std::abs(end->x) < 0.9f);
            CHECK(std::abs(end->y) < 0.9f);
            overlay_batch batch;
            batch.grid = overlay_grid{320, 240};
            draw_shot_preview(batch, data, view_proj);
            REQUIRE(batch.vertices.size() >= 2U * overlay_vertices_per_quad);
            // Plain where it comes into the picture, nearly gone at its end.
            const float first = batch.vertices.front().color.a;
            const float last = batch.vertices.back().color.a;
            CHECK(first > 0.5f);
            CHECK(last < 0.2f);
        }
    }
}

TEST_CASE("a fade starts the line away from the golfer's lead side, a draw towards it, for either hand") {
    for (const handedness hand : {handedness::right, handedness::left}) {
        const game_state stock_state = addressing(hand, 0.0f);
        const render_data stock = frame_for(stock_state);
        const render_data fade = frame_for(addressing(hand, 4.0f));
        const render_data draw = frame_for(addressing(hand, -4.0f));
        const glm::mat4 view_proj = view_proj_of(stock, 16.0f / 9.0f);
        const float stock_x = project_to_screen(view_proj, stock.osd_line.back())->x;
        const float fade_x = project_to_screen(view_proj, fade.osd_line.back())->x;
        const float draw_x = project_to_screen(view_proj, draw.osd_line.back())->x;
        // On screen right is the right-hander's fade side, the left-hander's draw side.
        const float fade_side = hand == handedness::right ? 1.0f : -1.0f;
        CHECK((fade_x - stock_x) * fade_side > 0.01f);
        CHECK((draw_x - stock_x) * fade_side < -0.01f);
    }
}

TEST_CASE("the OSD line is whole target pixels, white over a one-pixel black edge") {
    overlay_batch batch;
    batch.grid = overlay_grid{320, 240};
    draw_osd_line(batch, glm::vec2(-0.5f, -0.5f), glm::vec2(0.3f, 0.2f));
    REQUIRE(!batch.vertices.empty());
    const glm::vec2 pixel(2.0f / 320.0f, 2.0f / 240.0f);
    std::set<std::pair<int, int>> white;
    std::size_t black_quads = 0;
    for (std::size_t i = 0; i < batch.vertices.size(); i += overlay_vertices_per_quad) {
        glm::vec2 low(1.0e9f);
        glm::vec2 high(-1.0e9f);
        for (std::size_t k = i; k < i + overlay_vertices_per_quad; ++k) {
            low = glm::min(low, batch.vertices[k].position);
            high = glm::max(high, batch.vertices[k].position);
        }
        const glm::vec3 color(batch.vertices[i].color);
        if (color.r > 0.9f) {
            // One pixel, on the target's grid, after every edge quad.
            CHECK(near(high.x - low.x, pixel.x, 1.0e-5f));
            CHECK(near(high.y - low.y, pixel.y, 1.0e-5f));
            const float column = (low.x + 1.0f) / pixel.x;
            CHECK(near(column, std::round(column), 1.0e-3f));
            white.insert({static_cast<int>(std::round(column)), static_cast<int>(std::round((low.y + 1.0f) / pixel.y))});
            CHECK(black_quads > 0U);
        } else {
            CHECK(color.r < 0.05f);
            CHECK(near(high.x - low.x, 3.0f * pixel.x, 1.0e-5f));
            ++black_quads;
        }
    }
    // A connected line from end to end: as many pixels as its longer side.
    CHECK(white.size() == static_cast<std::size_t>(std::round(0.8f / pixel.x)) + 1U);
}


TEST_CASE("over the ball the HUD shows the preview and the swing clock, and no word for the setup") {
    game_state state = started_hole();
    CHECK(!frame_for(state).swing_dial);
    enter_addressing(state);
    const render_data data = frame_for(state);
    CHECK(data.swing_dial.has_value());
    CHECK(data.prompts.empty());
}

TEST_CASE("the swing dial curves right with a larger lower half, close to the bottom edge") {
    const swing_dial_style& style = shipped_text_assets().swing_dial;
    for (const int width : {480, 640, 840}) {
        overlay_batch batch;
        batch.grid = overlay_grid{width, 360};
        render_swing_dial dial;
        dial.backswing = 0.75f;
        dial.backswing_max = 1.1f;
        dial.window = 0.04f;
        draw_swing_dial(batch, shipped_text_assets(), dial, style);

        const float x_per_y = 360.0f / static_cast<float>(width);
        const float pivot_x = 1.0f - style.right_margin - style.radius * x_per_y;
        const float pivot_y = -1.0f + style.bottom_margin + style.radius;
        glm::vec2 low(1.0f);
        glm::vec2 high(-1.0f);
        float lower_area = 0.0f;
        float upper_area = 0.0f;
        for (const overlay_vertex& vertex : batch.vertices) {
            CHECK(vertex.position.x >= -1.0f);
            CHECK(vertex.position.x <= 1.0f);
            CHECK(vertex.position.y >= -1.0f);
            CHECK(vertex.position.y <= 1.0f);
        }
        for (std::size_t i = 0; i < batch.vertices.size(); i += 3U) {
            const overlay_vertex& vertex = batch.vertices[i];
            if (glm::vec3(vertex.color) != style.face || !near(vertex.color.a, style.face_alpha)) {
                continue;
            }
            const glm::vec2 a = vertex.position;
            const glm::vec2 b = batch.vertices[i + 1U].position;
            const glm::vec2 c = batch.vertices[i + 2U].position;
            for (const glm::vec2 point : {a, b, c}) {
                low = glm::min(low, point);
                high = glm::max(high, point);
            }
            const float area = std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) * 0.5f;
            if ((a.y + b.y + c.y) / 3.0f < pivot_y) {
                lower_area += area;
            } else {
                upper_area += area;
            }
        }
        CHECK(near(low.x, pivot_x, 1.0e-5f));
        CHECK(high.x > pivot_x + 0.30f * x_per_y);
        CHECK(low.y < -0.98f);
        CHECK(high.y - low.y > 0.70f);
        CHECK(high.y < -0.20f);
        CHECK(lower_area > upper_area * 1.35f);
        CHECK(pivot_y - low.y > (high.y - pivot_y) * 1.4f);
        CHECK(batch.truncated_text_count == 0U);
    }
}

TEST_CASE("the swing dial hand follows the right curve and overswings past the top to the left") {
    const swing_dial_style& style = shipped_text_assets().swing_dial;
    const float x_per_y = 360.0f / 640.0f;
    const glm::vec2 pivot(1.0f - style.right_margin - style.radius * x_per_y,
                          -1.0f + style.bottom_margin + style.radius);
    for (const float meter : {0.25f, 0.5f, 0.75f, 1.1f}) {
        overlay_batch batch;
        batch.grid = overlay_grid{640, 360};
        render_swing_dial dial;
        dial.backswing = 0.75f;
        dial.backswing_max = 1.1f;
        dial.meter = meter;
        dial.hand = swing_hand::on_time;
        draw_swing_dial(batch, shipped_text_assets(), dial, style);

        glm::vec2 head(0.0f);
        std::size_t count = 0;
        // The shaft's first quad, followed by its head on the track.
        for (std::size_t i = 0; i < batch.vertices.size(); ++i) {
            if (glm::vec3(batch.vertices[i].color) != style.hand_on_time) {
                continue;
            }
            i += overlay_vertices_per_quad;
            for (; i < batch.vertices.size(); ++i) {
                head += batch.vertices[i].position;
                ++count;
            }
            break;
        }
        REQUIRE(count > 0U);
        head /= static_cast<float>(count);
        if (meter < 1.0f) {
            CHECK(head.x > pivot.x + 0.02f);
        } else {
            CHECK(head.x < pivot.x - 0.02f);
        }
        if (meter < 0.5f) {
            CHECK(head.y < pivot.y - 0.1f);
        } else if (meter > 0.5f) {
            CHECK(head.y > pivot.y + 0.1f);
        }
    }
}
