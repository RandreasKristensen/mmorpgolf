#pragma once

// Where the paper course map lies and how the course sits on it: always
// north up, on paper shaped to the course (as wide for its height as the
// course, within bounds) so the course is as large as fits, the world <->
// paper mapping and the way north points on it. The mapping relative to the
// paper is the same at every window size (a course's paper is always the
// same shape), so a sheet built once (course_map_sheet.h) fits the paper at
// any window. GL-free.

#include "game/lighting_loader.h"
#include "renderer/overlay_batch.h"

#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

struct course_map_layout {
    glm::vec2 center{0.0f, 0.02f};
    glm::vec2 half_size{0.68f, 0.76f};
    glm::vec3 world_center{0.0f};
    // Clip units per world unit along x and y: equal on screen, so different
    // in clip units unless the target is square.
    glm::vec2 scale{0.01f};
};

// A course's paper is as much wider than tall as the course is east-west for
// its north-south (its outline's extent), but never narrower than square,
// where its corner chips would crowd, nor wider than this. The importer
// shapes the land it shows the same way (MAP_ASPECT_* in
// tooling/osm_import/osm_ground.py).
inline constexpr float course_map_least_aspect = 1.0f;
inline constexpr float course_map_most_aspect = 2.4f;
// The paper's half height in clip units (the target's), unless a wide paper
// has to shrink to fit the window.
inline constexpr float course_map_paper_half_height = 0.76f;
// Clip units between the paper's edge and the ground printed on it.
inline constexpr float course_map_inset = 0.025f;

// How much wider than tall `outline`'s paper is (1.5 without an outline).
float course_map_paper_aspect(const std::vector<glm::vec3>& outline);

// Target pixels per clip unit (a square grid when there is none).
glm::vec2 pixels_per_clip(overlay_grid grid);

// `outline` (the course's XZ outline; fewer than two points: a point at
// `fallback`) fitted north up to its paper inside a small margin, with world
// distances equal on screen along both axes of `grid`.
course_map_layout make_course_map_layout(const std::vector<glm::vec3>& outline, const glm::vec3& fallback, overlay_grid grid);
// `layout` (its center and half_size kept) with `outline` fitted north up to
// `drawable` pixels round its center: the course map's paper, or a course
// card's small map.
course_map_layout fit_course_map(course_map_layout layout, const std::vector<glm::vec3>& outline, const glm::vec3& fallback,
                                 glm::vec2 drawable, overlay_grid grid);

// `layout` zoomed `zoom` times about the paper point `focus` (-1..1 across
// and up its middle, unzoomed; game/course_map_view.h): the paper stays, the
// course on it grows.
course_map_layout zoom_course_map(course_map_layout layout, float zoom, glm::vec2 focus);
// The part of the paper (0..1 across and up, as a texture's coordinates) a
// sheet fitted to it shows zoomed so: its low and high corners.
struct course_map_window {
    glm::vec2 low{0.0f};
    glm::vec2 high{1.0f};
};
course_map_window zoomed_sheet_window(float zoom, glm::vec2 focus);
// Where `cursor` (overlay clip space) is on `outline`'s paper on `grid`
// (-1..1 across and up its middle), or none off it.
std::optional<glm::vec2> course_map_paper_point(const std::vector<glm::vec3>& outline, glm::vec2 cursor, overlay_grid grid);

// How far on that paper, in the same units, `travel` (clip units) is.
glm::vec2 course_map_paper_travel(const std::vector<glm::vec3>& outline, glm::vec2 travel, overlay_grid grid);

// World position -> overlay clip space: north (world -Z) up and east (+X)
// right, as a map is read.
glm::vec2 map_point(const course_map_layout& layout, const glm::vec3& position);
// The world point (height 0) a clip-space point on the paper lies over.
glm::vec3 map_world_point(const course_map_layout& layout, glm::vec2 clip);

// The way north (world -Z) points on the paper, a unit vector in screen
// pixels (x right, y up): always up.
glm::vec2 course_map_north(const course_map_layout& layout);

// The sheet's shadow and the paper under the ground; the creases are
// draw_course_map_folds, over the ground.
void draw_course_map_paper(overlay_batch& batch, const course_map_layout& layout, const map_inks& inks);
void draw_course_map_folds(overlay_batch& batch, const course_map_layout& layout, const map_inks& inks);
