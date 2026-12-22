#pragma once

// The map on a hole sign's face (hole_sign_face.h): the hole as it is played,
// up the upright face from the tee at the bottom to the pin at the top,
// fitted to the hole alone and showing everything of the course inside that
// frame (every hole's fairway, rough, greens, bunkers, water and trees, other
// holes faded into the ground) in the maps' inks (map_ink.h). It is drawn to
// be read at a glance: greens, bunkers, water and the hole's fairway
// outlined, the tee box and an arrow the way it points, the line of play
// dashed from there up to the green, a big flag on the pin and a north
// arrow in the corner it covers least of the hole. GL-free.

#include "game/hole_sign.h"
#include "game/lighting_loader.h"
#include "game/play_area.h"
#include "game/text_assets.h"
#include "physics/terrain.h"
#include "renderer/overlay_batch.h"

#include <optional>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

// The map's box on the face, in texels from the face's top-left corner.
inline constexpr int hole_sign_map_left = 6;
inline constexpr int hole_sign_map_top = 22;
inline constexpr int hole_sign_map_width = 84;
inline constexpr int hole_sign_map_height = 116;
// The north arrow's chip, square, in a corner of the map box.
inline constexpr int hole_sign_north_size = 15;

// How the hole lies in the map box: its tee-to-pin line up it, the tee at
// the bottom, fitted with a margin to the hole's ribbon (its line of play
// and the fairway and rough around it), its tee box and the green its pin is
// on, so nothing else stretches it. Map texel (column, row) counts from the
// box's top-left corner.
struct hole_sign_map_frame {
    glm::vec3 origin{0.0f};                   // the world point at the box centre
    glm::vec3 to_pin{0.0f, 0.0f, 1.0f};       // towards the map's top
    glm::vec3 far_side{-1.0f, 0.0f, 0.0f};    // the hole's right: towards the map's right
    float texels_per_unit = 1.0f;

    glm::vec3 world(float column, float row) const;
    // Where a point is in texels, fractional, and the texel it is in.
    glm::vec2 position(const glm::vec3& point) const;
    glm::ivec2 texel(const glm::vec3& point) const;
    // The way north (world -Z) points on the map: x right, y up.
    glm::vec2 north() const;
};

hole_sign_map_frame make_hole_sign_map_frame(const play_area& area, const hole_sign& sign);

// What the map shows at a point: the course's surface there (surface_at: any
// hole's zone, else any hole's fairway or rough), and whether it is `sign`'s
// own hole's (hole_owns_surface).
struct hole_sign_map_spot {
    terrain_material material = terrain_material::rough;
    bool own_hole = false;
};

// Nothing off every hole.
std::optional<hole_sign_map_spot> hole_sign_map_spot_at(const play_area& area, const hole_sign& sign, const glm::vec3& point);

// The spot's ink: other holes' fairway, rough and green faded into the
// sign's ground (map_hole_ink), bunkers and water as they are.
glm::vec3 hole_sign_map_ink(const map_inks& inks, const hole_sign_map_spot& spot);

// Appends the map in its box on the face (hole_sign_face.h's grid).
void draw_hole_sign_map(overlay_batch& batch, const text_assets& text, const play_area& area, const hole_sign& sign,
                        const map_inks& inks);
