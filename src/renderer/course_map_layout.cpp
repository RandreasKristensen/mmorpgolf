#include "renderer/course_map_layout.h"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/vector_relational.hpp>

namespace {
// The paper's most half width in clip units (of a target's half width 1).
constexpr float paper_most_half_width = 0.94f;
// Between the paper's edge and the course on it, as a share of the paper's
// half height, the same on screen both ways.
constexpr float map_margin_share = 0.08f;

// How strongly the creases through the paper's middle, and its worn edges, darken it.
constexpr float crease_alpha = 0.14f;
constexpr float edge_alpha = 0.22f;

// The paper's half size in clip units on a target of `per_clip` pixels per
// clip unit, `aspect` times as wide as tall.
glm::vec2 paper_half_size(const glm::vec2 per_clip, const float aspect) {
    const float half_width = course_map_paper_half_height * aspect * per_clip.y / per_clip.x;
    const float shrink = std::min(1.0f, paper_most_half_width / half_width);
    return glm::vec2(half_width, course_map_paper_half_height) * shrink;
}

// A world position on the paper's axes before scaling: east right, north up.
glm::vec2 north_up(const glm::vec3& position) {
    return glm::vec2(position.x, -position.z);
}

// The extent of `outline` north up (`fallback` alone when it is empty),
// at least a world unit each way, and its middle.
struct north_up_box {
    glm::vec2 span{1.0f};
    glm::vec2 middle{0.0f};
};

north_up_box north_up_bounds(const std::vector<glm::vec3>& outline, const glm::vec3& fallback) {
    glm::vec2 low = north_up(outline.empty() ? fallback : outline.front());
    glm::vec2 high = low;
    for (const glm::vec3& position : outline) {
        low = glm::min(low, north_up(position));
        high = glm::max(high, north_up(position));
    }
    return north_up_box{glm::max(high - low, glm::vec2(1.0f)), (low + high) * 0.5f};
}

// The paper's margin in clip units, the same on screen both ways.
glm::vec2 paper_margin(const glm::vec2 half_size, const glm::vec2 per_clip) {
    return glm::vec2(map_margin_share * half_size.y * per_clip.y) / per_clip;
}
}

float course_map_paper_aspect(const std::vector<glm::vec3>& outline) {
    if (outline.size() < 2) {
        return 1.5f;
    }
    const glm::vec2 span = north_up_bounds(outline, glm::vec3(0.0f)).span;
    // The course's shape inside the margin, the same share of the height on
    // every side: the paper is that much wider less the margins.
    const float course = span.x / span.y;
    return std::clamp(course * (1.0f - map_margin_share) + map_margin_share, course_map_least_aspect, course_map_most_aspect);
}

glm::vec2 pixels_per_clip(const overlay_grid grid) {
    if (grid.width <= 0 || grid.height <= 0) {
        return glm::vec2(1.0f);
    }
    return glm::vec2(static_cast<float>(grid.width), static_cast<float>(grid.height)) * 0.5f;
}

course_map_layout make_course_map_layout(const std::vector<glm::vec3>& outline, const glm::vec3& fallback, const overlay_grid grid) {
    const glm::vec2 per_clip = pixels_per_clip(grid);
    course_map_layout layout;
    layout.half_size = paper_half_size(per_clip, course_map_paper_aspect(outline));
    const glm::vec2 drawable = (layout.half_size - paper_margin(layout.half_size, per_clip)) * 2.0f * per_clip;
    return fit_course_map(layout, outline, fallback, drawable, grid);
}

course_map_layout fit_course_map(course_map_layout layout, const std::vector<glm::vec3>& outline, const glm::vec3& fallback,
                                 const glm::vec2 drawable, const overlay_grid grid) {
    const glm::vec2 per_clip = pixels_per_clip(grid);
    // Only the course: the map never moves while I walk, and what leaves it
    // is shown by an arrow at its edge.
    const north_up_box box = north_up_bounds(outline, fallback);
    const float pixels_per_unit = std::min(drawable.x / box.span.x, drawable.y / box.span.y);
    layout.world_center = glm::vec3(box.middle.x, 0.0f, -box.middle.y);
    layout.scale = glm::vec2(pixels_per_unit) / per_clip;
    return layout;
}

course_map_layout zoom_course_map(course_map_layout layout, const float zoom, const glm::vec2 focus) {
    layout.world_center = map_world_point(layout, layout.center + focus * layout.half_size);
    layout.scale *= zoom;
    return layout;
}

course_map_window zoomed_sheet_window(const float zoom, const glm::vec2 focus) {
    const glm::vec2 reach(1.0f / std::max(zoom, 1.0f));
    return course_map_window{(focus - reach) * 0.5f + 0.5f, (focus + reach) * 0.5f + 0.5f};
}

std::optional<glm::vec2> course_map_paper_point(const std::vector<glm::vec3>& outline, const glm::vec2 cursor, const overlay_grid grid) {
    course_map_layout layout;
    layout.half_size = paper_half_size(pixels_per_clip(grid), course_map_paper_aspect(outline));
    const glm::vec2 on_paper = (cursor - layout.center) / layout.half_size;
    if (glm::any(glm::greaterThan(glm::abs(on_paper), glm::vec2(1.0f)))) {
        return std::nullopt;
    }
    return on_paper;
}

glm::vec2 course_map_paper_travel(const std::vector<glm::vec3>& outline, const glm::vec2 travel, const overlay_grid grid) {
    return travel / paper_half_size(pixels_per_clip(grid), course_map_paper_aspect(outline));
}

glm::vec2 map_point(const course_map_layout& layout, const glm::vec3& position) {
    return layout.center + (north_up(position) - north_up(layout.world_center)) * layout.scale;
}

glm::vec3 map_world_point(const course_map_layout& layout, const glm::vec2 clip) {
    const glm::vec2 offset = (clip - layout.center) / layout.scale;
    return glm::vec3(layout.world_center.x + offset.x, 0.0f, layout.world_center.z - offset.y);
}

glm::vec2 course_map_north(const course_map_layout&) {
    return glm::vec2(0.0f, 1.0f);
}

void draw_course_map_paper(overlay_batch& batch, const course_map_layout& layout, const map_inks& inks) {
    draw_overlay_quad(batch, layout.center + glm::vec2(0.035f, -0.035f), layout.half_size, inks.paper_shadow, 0.42f);
    draw_overlay_quad(batch, layout.center, layout.half_size, inks.paper, 0.96f);
}

void draw_course_map_folds(overlay_batch& batch, const course_map_layout& layout, const map_inks& inks) {
    // The creases through the middle, two pixels wide either way, and only
    // darkening what they cross, so they never tint the ground.
    const glm::vec2 pixel = glm::vec2(1.0f) / pixels_per_clip(batch.grid);
    draw_overlay_quad(batch, layout.center, glm::vec2(layout.half_size.x, pixel.y), inks.fold, crease_alpha);
    draw_overlay_quad(batch, layout.center, glm::vec2(pixel.x, layout.half_size.y), inks.fold, crease_alpha);
    for (const float side : {1.0f, -1.0f}) {
        draw_overlay_quad(batch, layout.center + glm::vec2(0.0f, side * layout.half_size.y),
                          glm::vec2(layout.half_size.x, 0.012f), inks.fold, edge_alpha);
        draw_overlay_quad(batch, layout.center + glm::vec2(side * layout.half_size.x, 0.0f),
                          glm::vec2(0.012f, layout.half_size.y), inks.fold, edge_alpha);
    }
}
