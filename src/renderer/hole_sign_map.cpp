#include "renderer/hole_sign_map.h"

#include "game/area_surface.h"
#include "game/tee_box.h"
#include "game/text_ids.h"
#include "physics/ground_mesh.h"
#include "physics/terrain.h"
#include "physics/vector_math.h"
#include "renderer/hole_sign_face.h"
#include "renderer/map_ink.h"
#include "renderer/map_texels.h"
#include "renderer/pixel_font.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace {
const glm::vec3 chip_paint(0.09f, 0.20f, 0.12f);  // the face's panel paint

// Empty texels between the hole's extent and the map box's edges.
constexpr float map_margin_texels = 3.0f;

// How strongly a shape's edge texels darken towards the outline ink: greens,
// bunkers and water, and the hole's fairway against the rough.
constexpr float shape_outline = 0.6f;
constexpr float fairway_outline = 0.35f;
// The tee box at least this many texels each way; the arrow the way it
// points this long, its head this long either side; the line of play's
// dashes and gaps this long.
constexpr float least_tee_texels = 3.0f;
constexpr float tee_arrow_texels = 7.0f;
constexpr float tee_arrow_head = 2.0f;
constexpr float aim_dash_texels = 2.5f;
// The flag: a stick this many texels high on the pin, a square flag this big
// at its top.
constexpr int flagstick_texels = 7;
constexpr int flag_texels = 3;
// A tree's crown at least this many texels across its middle.
constexpr float least_crown_texels = 0.6f;

// A whole-texel rectangle on the face: columns from the left, rows from the
// top (as hole_sign_texels), clipped to `clip`.
void fill_texels(overlay_batch& batch, int left, int top, int width, int height, const ui_rect& clip, const glm::vec3 color) {
    const ui_rect rect = hole_sign_texels(left, top, width, height);
    const float x0 = std::max(rect_left(rect), rect_left(clip));
    const float x1 = std::min(rect_right(rect), rect_right(clip));
    const float y0 = std::max(rect_bottom(rect), rect_bottom(clip));
    const float y1 = std::min(rect_top(rect), rect_top(clip));
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    draw_overlay_quad(batch, glm::vec2((x0 + x1) * 0.5f, (y0 + y1) * 0.5f), glm::vec2((x1 - x0) * 0.5f, (y1 - y0) * 0.5f), color);
}

// The material a hole sign's map prints for `surface`: a zone's or a hole's
// ground; none elsewhere, which is the sign's ground.
std::optional<terrain_material> printed_material(const area_surface& surface) {
    if (!surface.zone && !surface.on_hole) {
        return std::nullopt;
    }
    return surface.material;
}

const terrain_mesh* own_ribbon(const play_area& area, const hole_sign& sign) {
    return sign.area_hole < area.holes.size() ? &area.holes[sign.area_hole] : nullptr;
}

bool outlined_shape(const terrain_material material) {
    return material == terrain_material::green || material == terrain_material::bunker || material == terrain_material::water;
}

bool rough_or_off(const std::optional<hole_sign_map_spot>& spot) {
    return !spot || spot->material == terrain_material::rough || spot->material == terrain_material::heavy_rough;
}

bool inside_map(const glm::ivec2 texel) {
    return texel.x >= 0 && texel.y >= 0 && texel.x < hole_sign_map_width && texel.y < hole_sign_map_height;
}

// `v` made a unit vector, or `fallback` when it has no length.
glm::vec2 unit_or(const glm::vec2 v, const glm::vec2 fallback) {
    const float length = glm::length(v);
    return length > 1.0e-6f ? v / length : fallback;
}

glm::ivec2 floored(const glm::vec2 at) {
    return glm::ivec2(static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)));
}

// The map's texels, painted as one grid and then drawn as runs of equal ink.
class sign_map {
public:
    sign_map(const play_area& area, const hole_sign& sign, const hole_sign_map_frame& frame, const map_inks& inks)
        : area_(area), sign_(sign), frame_(frame), inks_(inks),
          spots_(static_cast<std::size_t>(hole_sign_map_width * hole_sign_map_height)),
          ink_grid_(spots_.size(), inks.sign_ground) {}

    // Every texel's surface in its ink, the edges of its shapes outlined.
    void paint_ground() {
        for (int row = 0; row < hole_sign_map_height; ++row) {
            for (int column = 0; column < hole_sign_map_width; ++column) {
                spots_[index(column, row)] = hole_sign_map_spot_at(area_, sign_, middle_of(column, row));
            }
        }
        for (int row = 0; row < hole_sign_map_height; ++row) {
            for (int column = 0; column < hole_sign_map_width; ++column) {
                const std::optional<hole_sign_map_spot>& spot = spots_[index(column, row)];
                if (spot) {
                    ink_grid_[index(column, row)] =
                        glm::mix(hole_sign_map_ink(inks_, *spot), inks_.sign_outline, outline_at(column, row, *spot));
                }
            }
        }
    }

    // Every tree's crown, its real size or at least a texel.
    void paint_trees() {
        for (const tree_instance& tree : area_.trees) {
            if (tree.shape.kind == tree_kind::tree) {
                disc(frame_.position(tree.position), std::max(least_crown_texels, tree.shape.leaf_radius * frame_.texels_per_unit),
                     inks_.tree);
            }
        }
    }

    // The tee box in the aim's ink inside an outline, and an arrow from its
    // front the way it points.
    void paint_tee() {
        const tee_box* box = hole_tee_box(area_.tee_boxes, sign_.area_hole);
        const glm::vec3 tee = box ? box->center : sign_.line_of_play.front();
        const glm::vec3 down = box ? box->down_hole : sign_.down_hole;
        const glm::vec3 across(-down.z, 0.0f, down.x);
        const float least = 0.5f * least_tee_texels / frame_.texels_per_unit;
        const float half_length = std::max(box ? box->half_length : 0.0f, least);
        const float half_width = std::max(box ? box->half_width : 0.0f, least);
        const float texel = 1.0f / frame_.texels_per_unit;
        const auto on_tee = [&](const glm::vec3& point, const float grow) {
            const glm::vec3 offset = horizontal(point - tee);
            return std::abs(glm::dot(offset, down)) <= half_length + grow && std::abs(glm::dot(offset, across)) <= half_width + grow;
        };
        for (int row = 0; row < hole_sign_map_height; ++row) {
            for (int column = 0; column < hole_sign_map_width; ++column) {
                const glm::vec3 point = middle_of(column, row);
                if (on_tee(point, 0.0f)) {
                    set(glm::ivec2(column, row), inks_.sign_aim);
                } else if (on_tee(point, texel)) {
                    set(glm::ivec2(column, row), inks_.sign_outline);
                }
            }
        }
        tee_front_ = frame_.position(tee + down * (half_length + texel));
        const glm::vec2 way = unit_or(frame_.position(tee + down) - frame_.position(tee), glm::vec2(0.0f, -1.0f));
        const glm::vec2 side(-way.y, way.x);
        const glm::vec2 tip = tee_front_ + way * tee_arrow_texels;
        line(tee_front_, tip, inks_.sign_aim);
        for (const float s : {-1.0f, 1.0f}) {
            line(tip, tip - way * tee_arrow_head + side * (s * tee_arrow_head), inks_.sign_aim);
        }
    }

    // The line of play dashed on past the arrow's tip until it reaches the green.
    void paint_line_of_play() {
        std::vector<glm::vec2> points{tee_front_};
        for (std::size_t i = 1; i < sign_.line_of_play.size(); ++i) {
            points.push_back(frame_.position(sign_.line_of_play[i]));
        }
        const float from_tee = tee_arrow_texels + tee_arrow_head + 1.0f;
        float along = 0.0f;
        for (std::size_t i = 1; i < points.size(); ++i) {
            const glm::vec2 step = points[i] - points[i - 1];
            const float length = glm::length(step);
            for (float t = 0.0f; t < length; t += 0.5f) {
                const glm::ivec2 texel = floored(points[i - 1] + step * (t / length));
                if (!inside_map(texel)) {
                    continue;
                }
                const std::optional<hole_sign_map_spot>& spot = spots_[index(texel.x, texel.y)];
                if (spot && spot->own_hole && spot->material == terrain_material::green) {
                    return;
                }
                const float dashed = along + t - from_tee;
                if (dashed >= 0.0f && static_cast<int>(dashed / aim_dash_texels) % 2 == 0) {
                    set(texel, inks_.sign_aim);
                }
            }
            along += length;
        }
    }

    // The flagstick standing on the pin, its flag flying to the right at the top.
    void paint_flag() {
        const glm::ivec2 pin = frame_.texel(sign_.line_of_play.back());
        for (int up = 0; up < flagstick_texels; ++up) {
            set(pin - glm::ivec2(0, up), inks_.flagstick);
        }
        for (int row = 0; row < flag_texels; ++row) {
            for (int column = 1; column <= flag_texels; ++column) {
                set(glm::ivec2(pin.x + column, pin.y - flagstick_texels + 1 + row), inks_.flag);
            }
        }
    }

    // The top-left texel of the corner of the box (the top ones first) where
    // the north arrow's chip covers the least of the hole.
    glm::ivec2 north_corner() const {
        const int far_column = hole_sign_map_width - hole_sign_north_size;
        const int far_row = hole_sign_map_height - hole_sign_north_size;
        glm::ivec2 best(far_column, 0);
        int least = std::numeric_limits<int>::max();
        for (const glm::ivec2 corner : {glm::ivec2(far_column, 0), glm::ivec2(0, 0), glm::ivec2(far_column, far_row), glm::ivec2(0, far_row)}) {
            int covered = 0;
            for (int row = corner.y; row < corner.y + hole_sign_north_size; ++row) {
                for (int column = corner.x; column < corner.x + hole_sign_north_size; ++column) {
                    const std::optional<hole_sign_map_spot>& spot = spots_[index(column, row)];
                    covered += spot && spot->own_hole ? 1 : 0;
                }
            }
            if (covered < least) {
                least = covered;
                best = corner;
            }
        }
        return best;
    }

    void draw(overlay_batch& batch, const ui_rect& clip) const {
        paint_ink_runs(
            hole_sign_map_width, hole_sign_map_height,
            [&](const int column, const int row) -> std::optional<glm::vec3> { return ink_grid_[index(column, row)]; },
            [&](const int row, const int start, const int length, const glm::vec3 ink) {
                fill_texels(batch, hole_sign_map_left + start, hole_sign_map_top + row, length, 1, clip, ink);
            });
    }

private:
    std::size_t index(const int column, const int row) const {
        return static_cast<std::size_t>(row * hole_sign_map_width + column);
    }

    glm::vec3 middle_of(const int column, const int row) const {
        return frame_.world(static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f);
    }

    void set(const glm::ivec2 texel, const glm::vec3 ink) {
        if (inside_map(texel)) {
            ink_grid_[index(texel.x, texel.y)] = ink;
        }
    }

    // How far a texel darkens at its shape's edge: a green, bunker or pond's
    // where any neighbour is something else, the hole's fairway's where one
    // is rough or off the holes.
    float outline_at(const int column, const int row, const hole_sign_map_spot& spot) const {
        const bool shape = outlined_shape(spot.material);
        const bool fairway = spot.own_hole && spot.material == terrain_material::fairway;
        if (!shape && !fairway) {
            return 0.0f;
        }
        for (const glm::ivec2 step : {glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1), glm::ivec2(0, -1)}) {
            const glm::ivec2 next(column + step.x, row + step.y);
            if (!inside_map(next)) {
                continue;
            }
            const std::optional<hole_sign_map_spot>& other = spots_[index(next.x, next.y)];
            if (shape && (!other || other->material != spot.material)) {
                return shape_outline;
            }
            if (fairway && rough_or_off(other)) {
                return fairway_outline;
            }
        }
        return 0.0f;
    }

    void disc(const glm::vec2 center, const float radius, const glm::vec3 ink) {
        const glm::ivec2 middle = floored(center);
        const int reach = static_cast<int>(std::ceil(radius));
        for (int row = middle.y - reach; row <= middle.y + reach; ++row) {
            for (int column = middle.x - reach; column <= middle.x + reach; ++column) {
                const glm::vec2 at(static_cast<float>(column) + 0.5f, static_cast<float>(row) + 0.5f);
                // Its own texel at least, however small.
                if (glm::length(at - center) <= radius || glm::ivec2(column, row) == middle) {
                    set(glm::ivec2(column, row), ink);
                }
            }
        }
    }

    void line(const glm::vec2 from, const glm::vec2 to, const glm::vec3 ink) {
        const int steps = std::max(1, static_cast<int>(std::ceil(glm::length(to - from) * 2.0f)));
        for (int i = 0; i <= steps; ++i) {
            set(floored(from + (to - from) * (static_cast<float>(i) / static_cast<float>(steps))), ink);
        }
    }

    const play_area& area_;
    const hole_sign& sign_;
    const hole_sign_map_frame& frame_;
    const map_inks& inks_;
    std::vector<std::optional<hole_sign_map_spot>> spots_;
    std::vector<glm::vec3> ink_grid_;
    glm::vec2 tee_front_{0.0f};
};

// The north arrow on a chip of the sign's paint in `corner` of the map box:
// an arrow through the chip's middle the way north lies on the map, and N
// past its tip.
void draw_north_arrow(overlay_batch& batch, const text_assets& text, const hole_sign_map_frame& frame, const glm::ivec2 corner,
                      const map_inks& inks) {
    const int left = hole_sign_map_left + corner.x;
    const int top = hole_sign_map_top + corner.y;
    const ui_rect chip = hole_sign_texels(left, top, hole_sign_north_size, hole_sign_north_size);
    fill_texels(batch, left, top, hole_sign_north_size, hole_sign_north_size, chip, inks.sign_outline);
    fill_texels(batch, left + 1, top + 1, hole_sign_north_size - 2, hole_sign_north_size - 2, chip, chip_paint);
    // In texels from the chip's top-left corner, rows growing down.
    const glm::vec2 middle(static_cast<float>(hole_sign_north_size) * 0.5f);
    const glm::vec2 north = frame.north() * glm::vec2(1.0f, -1.0f);
    const glm::vec2 side(-north.y, north.x);
    const auto dot = [&](const glm::vec2 at) {
        const glm::ivec2 texel = floored(at);
        fill_texels(batch, left + texel.x, top + texel.y, 1, 1, chip, inks.sign_aim);
    };
    const glm::vec2 tail = middle - north * 5.5f;
    const glm::vec2 tip = middle + north * 1.0f;
    for (int i = 0; i <= 20; ++i) {
        const float t = static_cast<float>(i) / 20.0f;
        dot(tail + (tip - tail) * t);
        for (const float s : {-1.0f, 1.0f}) {
            dot(tip + (-north + side * s) * (2.5f * t));
        }
    }
    const glm::ivec2 letter = floored(middle + north * 4.0f - glm::vec2(3.5f, 4.5f) + glm::vec2(0.5f));
    draw_label(batch, text.font, with_color(find_text_style(text, style_course_map_scale), inks.sign_aim),
               lookup_text(text, text_course_map_north), hole_sign_texels(left + letter.x, top + letter.y, 7, 9));
}
}

glm::vec3 hole_sign_map_frame::world(const float column, const float row) const {
    const float across = (column - static_cast<float>(hole_sign_map_width) * 0.5f) / texels_per_unit;
    const float towards_pin = (static_cast<float>(hole_sign_map_height) * 0.5f - row) / texels_per_unit;
    return origin + to_pin * towards_pin + far_side * across;
}

glm::vec2 hole_sign_map_frame::position(const glm::vec3& point) const {
    const glm::vec3 offset = horizontal(point - origin);
    return glm::vec2(static_cast<float>(hole_sign_map_width) * 0.5f + glm::dot(offset, far_side) * texels_per_unit,
                     static_cast<float>(hole_sign_map_height) * 0.5f - glm::dot(offset, to_pin) * texels_per_unit);
}

glm::ivec2 hole_sign_map_frame::texel(const glm::vec3& point) const {
    return floored(position(point));
}

glm::vec2 hole_sign_map_frame::north() const {
    const glm::vec3 north(0.0f, 0.0f, -1.0f);
    return unit_or(glm::vec2(glm::dot(north, far_side), glm::dot(north, to_pin)), glm::vec2(0.0f, 1.0f));
}

hole_sign_map_frame make_hole_sign_map_frame(const play_area& area, const hole_sign& sign) {
    hole_sign_map_frame frame;
    if (sign.line_of_play.empty()) {
        return frame;
    }
    const glm::vec3 tee = sign.line_of_play.front();
    frame.to_pin = safe_normalize(horizontal(sign.line_of_play.back() - tee), sign.down_hole);
    // The hole's right, looking from the tee to the pin.
    frame.far_side = glm::vec3(-frame.to_pin.z, 0.0f, frame.to_pin.x);

    glm::vec2 low(std::numeric_limits<float>::max());
    glm::vec2 high(std::numeric_limits<float>::lowest());
    const auto cover = [&](const glm::vec3& point) {
        const glm::vec3 offset = horizontal(point - tee);
        const glm::vec2 local(glm::dot(offset, frame.to_pin), glm::dot(offset, frame.far_side));
        low = glm::min(low, local);
        high = glm::max(high, local);
    };
    const terrain_mesh* ribbon = own_ribbon(area, sign);
    if (ribbon != nullptr && !ribbon->vertices.empty()) {
        for (const terrain_vertex& vertex : ribbon->vertices) {
            cover(vertex.position);
        }
    } else {
        for (const glm::vec3& point : sign.line_of_play) {
            cover(point + frame.far_side * sign.half_width);
            cover(point - frame.far_side * sign.half_width);
        }
    }
    if (const tee_box* box = hole_tee_box(area.tee_boxes, sign.area_hole)) {
        const glm::vec3 across(-box->down_hole.z, 0.0f, box->down_hole.x);
        for (const float along : {-1.0f, 1.0f}) {
            for (const float side : {-1.0f, 1.0f}) {
                cover(box->center + box->down_hole * (along * box->half_length) + across * (side * box->half_width));
            }
        }
    }
    const glm::vec3 pin = sign.line_of_play.back();
    for (const material_zone& zone : area.zones) {
        if (zone.type != material_zone_type::green || !zone_contains(zone, pin)) {
            continue;
        }
        for (const glm::vec2& point : zone.outline) {
            cover(glm::vec3(point.x, 0.0f, point.y));
        }
    }

    // Up the box from its margin at the bottom to the flag's height at the top.
    const float top_room = static_cast<float>(flagstick_texels);
    const glm::vec2 span = glm::max(high - low, glm::vec2(1.0f));
    frame.texels_per_unit = std::min((static_cast<float>(hole_sign_map_height) - map_margin_texels - top_room) / span.x,
                                     (static_cast<float>(hole_sign_map_width) - map_margin_texels * 2.0f) / span.y);
    const float centre_up = high.x - (static_cast<float>(hole_sign_map_height) * 0.5f - top_room) / frame.texels_per_unit;
    frame.origin = tee + frame.to_pin * centre_up + frame.far_side * ((low.y + high.y) * 0.5f);
    return frame;
}

std::optional<hole_sign_map_spot> hole_sign_map_spot_at(const play_area& area, const hole_sign& sign, const glm::vec3& point) {
    const area_surface surface = surface_at(area, point);
    const std::optional<terrain_material> material = printed_material(surface);
    if (!material) {
        return std::nullopt;
    }
    return hole_sign_map_spot{*material, hole_owns_surface(area, surface, sign.area_hole, point)};
}

glm::vec3 hole_sign_map_ink(const map_inks& inks, const hole_sign_map_spot& spot) {
    return map_hole_ink(inks, spot.material, spot.own_hole);
}

void draw_hole_sign_map(overlay_batch& batch, const text_assets& text, const play_area& area, const hole_sign& sign,
                        const map_inks& inks) {
    if (sign.line_of_play.empty()) {
        return;
    }
    const hole_sign_map_frame frame = make_hole_sign_map_frame(area, sign);
    sign_map painted(area, sign, frame, inks);
    painted.paint_ground();
    painted.paint_trees();
    painted.paint_tee();
    painted.paint_line_of_play();
    painted.paint_flag();
    painted.draw(batch, hole_sign_texels(hole_sign_map_left, hole_sign_map_top, hole_sign_map_width, hole_sign_map_height));
    draw_north_arrow(batch, text, frame, painted.north_corner(), inks);
}
