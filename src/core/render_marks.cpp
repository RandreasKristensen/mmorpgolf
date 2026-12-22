#include "core/render_marks.h"

#include "game/course_care.h"
#include "game/golf_cart.h"
#include "game/mode_dispatch.h"
#include "physics/vector_math.h"
#include "renderer/swing_club.h"

#include <algorithm>
#include <cmath>

namespace {
// How far from me marks are drawn, how finely a rut follows the ground, and a
// divot's turf in the air.
constexpr float drawn_within_meters = 160.0f;
constexpr float rut_step_meters = 0.25f;
constexpr int bowl_points = 12;
// Marks lie on the full ground; a far chunk is drawn coarser and may rise over
// it by its accepted error (renderer/render_mesh_lod.h), so, as the overlay is,
// they are lifted more the further they are from the eye, from a few millimetres.
constexpr float mark_lift_meters = 0.003f;
constexpr float mark_lift_per_meter = 0.0004f;
constexpr float throw_seconds = 0.5f;
constexpr float throw_height_meters = 0.8f;
// What is in hand hangs at my right side, as a carried flag does
// (flag_play.cpp): a divot and a bottle at the hand, a rake upright, head down.
constexpr float held_side_meters = 0.3f;
constexpr float held_hand_meters = 0.75f;
constexpr float held_rake_foot_meters = 0.05f;
constexpr float rake_handle_meters = 1.6f;
constexpr float rake_head_meters = 0.5f;
// A sand bottle as it stands in a cart's holder.
constexpr float bottle_meters = 0.28f;
constexpr float bottle_width_meters = 0.09f;

// What a club or ball cuts is drawn as much bigger than real as the club head
// and ball are (swing_club.h club_head_scale), so a divot matches the drawn
// club that took it; its real size still plays. A divot still starts at the
// ball. Footprints and ruts are people's and carts', drawn as they are.
ground_mark drawn_mark(ground_mark mark, const float scale) {
    const bool divot = mark.kind == mark_kind::divot_hole || mark.kind == mark_kind::filled_divot;
    if (!divot && mark.kind != mark_kind::pitch_mark && mark.kind != mark_kind::sand_crater) {
        return mark;
    }
    if (divot) {
        mark.centre += yaw_direction(mark.yaw) * (0.5f * (scale - 1.0f) * mark.length);
    }
    mark.length *= scale;
    mark.width *= scale;
    return mark;
}

ground_paint paint_of(const ground_mark& mark) {
    switch (mark.kind) {
    case mark_kind::divot_hole: return ground_paint::soil;
    case mark_kind::filled_divot: return ground_paint::sand_fill;
    case mark_kind::pitch_mark: return ground_paint::green_dent;
    case mark_kind::tyre_rut:
        return mark.ground == terrain_material::green    ? ground_paint::green_dent
             : mark.ground == terrain_material::bunker ? ground_paint::sand_shadow
                                                       : ground_paint::turf_track;
    case mark_kind::footprint:
    case mark_kind::sand_crater: return ground_paint::sand_shadow;
    }
    return ground_paint::soil;
}

glm::vec3 on_ground(const play_area& area, const glm::vec3& point) {
    return glm::vec3(point.x, sample_area(area, point).point.y, point.z);
}

// A mark's corner on the ground, lifted towards the eye by its distance.
struct mark_ground {
    const play_area& area;
    glm::vec3 eye{0.0f};
    float unit = 1.0f;

    glm::vec3 at(const glm::vec3& point) const {
        glm::vec3 out = on_ground(area, point);
        out.y += (mark_lift_meters + mark_lift_per_meter * glm::length(out - eye) * unit) / unit;
        return out;
    }
};

// One triangle, turned to face up.
void add_triangle(std::vector<glm::vec3>& out, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    const bool up = glm::cross(b - a, c - a).y >= 0.0f;
    out.push_back(a);
    out.push_back(up ? b : c);
    out.push_back(up ? c : b);
}

void drape(std::vector<glm::vec3>& out, const mark_ground& ground, const ground_mark& mark) {
    const glm::vec3 forward = yaw_direction(mark.yaw);
    const glm::vec3 left = yaw_left(forward);
    const float half_length = 0.5f * mark.length;
    const float half_width = 0.5f * mark.width;
    if (mark.kind == mark_kind::tyre_rut) {
        const int steps = std::max(1, static_cast<int>(std::ceil(mark.length / rut_step_meters)));
        glm::vec3 last_left{0.0f};
        glm::vec3 last_right{0.0f};
        for (int i = 0; i <= steps; ++i) {
            const glm::vec3 along = mark.centre + forward * (-half_length + mark.length * static_cast<float>(i) / static_cast<float>(steps));
            const glm::vec3 to_left = ground.at(along + left * half_width);
            const glm::vec3 to_right = ground.at(along - left * half_width);
            if (i > 0) {
                add_triangle(out, last_left, last_right, to_right);
                add_triangle(out, last_left, to_right, to_left);
            }
            last_left = to_left;
            last_right = to_right;
        }
        return;
    }
    const glm::vec3 middle = ground.at(mark.centre);
    glm::vec3 last{0.0f};
    for (int i = 0; i <= bowl_points; ++i) {
        const float angle = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(bowl_points);
        const glm::vec3 edge = ground.at(mark.centre + forward * (half_length * std::cos(angle)) + left * (half_width * std::sin(angle)));
        if (i > 0) {
            add_triangle(out, middle, last, edge);
        }
        last = edge;
    }
}

void add_pieces(render_data& data, const game_state& game, const std::int64_t now) {
    const float unit = game.tuning.scale.meters_per_world_unit;
    const float scale = club_head_scale(game.tuning.scale);
    for (const turf_piece& piece : game.marks.pieces) {
        if (piece.made_at_ms > now || turf_piece_held(game, piece.id)) {
            continue;
        }
        const float flown = static_cast<float>(now - piece.made_at_ms) / 1000.0f;
        glm::vec3 at = piece.position;
        float yaw = piece.yaw;
        if (flown < throw_seconds) {
            const float t = flown / throw_seconds;
            at = piece.from + (piece.position - piece.from) * t;
            at.y += 4.0f * t * (1.0f - t) * throw_height_meters / unit;
            yaw = piece.yaw * t;
        }
        const float length = scale * piece.length;
        const float width = scale * piece.width;
        const float thickness = 0.4f * width;
        if (piece.whole) {
            data.turf_pieces.push_back(render_turf_piece{at, yaw, length, width, thickness});
            continue;
        }
        // Broken: clods scattered round where it fell, the same each frame.
        for (int i = 0; i < 4; ++i) {
            const float angle = yaw + glm::half_pi<float>() * static_cast<float>(i);
            const glm::vec3 spot = at + yaw_direction(angle) * (0.4f * length);
            data.turf_pieces.push_back(render_turf_piece{on_ground(game.area, spot), angle, 0.35f * length, 0.5f * width,
                                                         0.6f * thickness});
        }
    }
}

// What my hands hold, beside me on foot.
void add_held(render_data& data, const game_state& game) {
    if (game.care.holding == care_hold::none || !on_foot(game)) {
        return;
    }
    const float unit = game.tuning.scale.meters_per_world_unit;
    const float yaw = game.player.yaw;
    const glm::vec3 side = game.player.position - yaw_left(yaw_direction(yaw)) * (held_side_meters / unit);
    switch (game.care.holding) {
    case care_hold::turf:
        for (const turf_piece& piece : game.marks.pieces) {
            if (piece.id == game.care.item) {
                const float scale = club_head_scale(game.tuning.scale);
                data.turf_pieces.push_back(render_turf_piece{side + world_up * (held_hand_meters / unit), yaw, scale * piece.length,
                                                             scale * piece.width, 0.4f * scale * piece.width});
            }
        }
        break;
    case care_hold::sand_bottle:
        data.turf_pieces.push_back(render_turf_piece{side + world_up * ((held_hand_meters - bottle_meters) / unit), yaw,
                                                     bottle_width_meters / unit, bottle_width_meters / unit, bottle_meters / unit,
                                                     ground_box_paint::sand_bottle});
        break;
    case care_hold::rake: {
        const glm::vec3 foot = side + world_up * (held_rake_foot_meters / unit);
        data.turf_pieces.push_back(render_turf_piece{foot, yaw, 0.03f / unit, 0.03f / unit, rake_handle_meters / unit,
                                                     ground_box_paint::rake});
        data.turf_pieces.push_back(render_turf_piece{foot, yaw, 0.05f / unit, rake_head_meters / unit, 0.05f / unit,
                                                     ground_box_paint::rake});
        break;
    }
    case care_hold::none:
        break;
    }
}

// A sand bottle in every upright cart's holder, but one in my hands: the cart's supply, never used up.
void add_cart_bottles(render_data& data, const game_state& game) {
    const float unit = game.tuning.scale.meters_per_world_unit;
    for (const cart_in_world& cart : carts_in_world(game)) {
        if (cart.condition != cart_condition::upright || cart.falling || bottle_taken_from(game, cart.owner)) {
            continue;
        }
        const glm::vec3 spot = sand_bottle_spot(cart.pose.position, cart.pose.yaw, game.tuning.cart);
        data.turf_pieces.push_back(render_turf_piece{spot, cart.pose.yaw,
                                                     bottle_width_meters / unit, bottle_width_meters / unit, bottle_meters / unit,
                                                     ground_box_paint::sand_bottle});
    }
}

// The grass a mark cut (a divot hole) or pressed (a tyre's track) off the
// fairway, as a stroke along its length: the nearest to the eye first.
void add_grass_cleared(render_data& data, const game_state& game, const std::int64_t now) {
    struct stroke {
        glm::vec4 from;
        glm::vec4 to;
        float distance;
    };
    std::vector<stroke> strokes;
    const float scale = club_head_scale(game.tuning.scale);
    for (const ground_mark& real : game.marks.marks) {
        const ground_mark mark = drawn_mark(real, scale);
        const bool grassy = mark.ground == terrain_material::rough || mark.ground == terrain_material::heavy_rough;
        const bool cuts = mark.kind == mark_kind::divot_hole || mark.kind == mark_kind::filled_divot || mark.kind == mark_kind::tyre_rut;
        if (!grassy || !cuts || mark.made_at_ms > now) {
            continue;
        }
        const glm::vec3 half = yaw_direction(mark.yaw) * (0.5f * std::max(0.0f, mark.length - mark.width));
        const glm::vec3 a = mark.centre - half;
        const glm::vec3 b = mark.centre + half;
        strokes.push_back(stroke{glm::vec4(a.x, a.z, 0.5f * mark.width, 0.0f), glm::vec4(b.x, b.z, 0.0f, 0.0f),
                                 horizontal_distance(mark.centre, data.camera_position)});
    }
    std::sort(strokes.begin(), strokes.end(), [](const stroke& x, const stroke& y) { return x.distance < y.distance; });
    data.grass_cleared.clear();
    for (std::size_t i = 0; i < strokes.size() && i < static_cast<std::size_t>(grass_cleared_max); ++i) {
        data.grass_cleared.push_back(strokes[i].from);
        data.grass_cleared.push_back(strokes[i].to);
    }
}
}

void add_ground_marks(render_data& data, const game_state& game) {
    data.ground_marks = render_ground_marks{};
    data.turf_pieces.clear();
    const std::int64_t now = shot_unix_ms(game);
    const float within = drawn_within_meters / game.tuning.scale.meters_per_world_unit;
    const mark_ground ground{game.area, data.camera_position, game.tuning.scale.meters_per_world_unit};
    for (const ground_mark& mark : game.marks.marks) {
        if (mark.made_at_ms <= now && horizontal_distance(mark.centre, game.player.position) <= within) {
            drape(data.ground_marks.triangles[static_cast<std::size_t>(paint_of(mark))], ground,
                  drawn_mark(mark, club_head_scale(game.tuning.scale)));
        }
    }
    add_pieces(data, game, now);
    add_grass_cleared(data, game, now);
    add_held(data, game);
    add_cart_bottles(data, game);
    // Each rake lying: its handle, and its head across the far end.
    const float unit = game.tuning.scale.meters_per_world_unit;
    for (const lying_rake& rake : game.marks.rakes) {
        if (rake.carried) {
            continue;
        }
        const glm::vec3 head = rake.position + yaw_direction(rake.yaw) * (0.8f / unit);
        data.turf_pieces.push_back(render_turf_piece{rake.position, rake.yaw, 1.6f / unit, 0.03f / unit, 0.03f / unit, ground_box_paint::rake});
        data.turf_pieces.push_back(render_turf_piece{head, rake.yaw, 0.05f / unit, 0.5f / unit, 0.05f / unit, ground_box_paint::rake});
    }
}
