#pragma once

// The golf cart, its model (a `cart` model in assets/world/props/) drawn
// into the prop batch: every cart whole, on the ground (game/golf_cart.h
// carts_in_world), mine too while I sit in it and look round inside it, a
// sunk one on its pond's bed. It
// tilts with the ground under its wheels and stands a little clear of it
// (cart_on_ground); going over or lying, it is drawn in the orientation the
// fall gives it (physics/cart_fall.h), its lowest point always on the ground
// (cart_rolled). Its body
// wears its owner's paint (game/gear_paint.h). Its wheels and steering
// wheel turn, at its model's points. My radio's face lights its display's
// dots on the cart it plays from. GL-free.

#include "game/gear_paint.h"
#include "game/lighting_loader.h"
#include "game/prop_loader.h"
#include "renderer/bag_club.h"
#include "renderer/prop_batch.h"

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

// A bag strapped on a cart: its model, in its owner's bag paint.
struct render_strapped_bag {
    std::string model;
    gear_paint paint;
    std::vector<render_bag_club> clubs;  // the clubs standing in it
};

// The cart radio's display as lit (core/cart_radio.h): `rows` x `columns`
// dots, row by row from the top, each row from the seat's left.
struct render_radio_face {
    int columns = 0;
    int rows = 0;
    std::vector<std::uint8_t> lit;
};

// A cart drawn whole: under the middle of its seat at the bottom of its
// wheels, facing along `yaw` (see yaw_direction in physics/vector_math.h),
// its roof towards `up`; or, given, its front towards `forward` (square to `up`).
struct render_cart {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    bool driven = false;  // someone at its wheel: its headlights are on
    float steer = 0.0f;   // its steering wheel's turn, -1 to 1, positive to the left
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    std::optional<glm::vec3> forward;
    std::string model;    // its cart item's model
    gear_paint paint;  // its owner's
    std::map<std::string, render_strapped_bag> bags;  // a mount of its model -> the bag strapped there (bag_batch.h)
    std::uint64_t owner = 0;  // whose cart (0: mine)
    std::optional<render_radio_face> radio;  // my radio's face, on the cart it plays from
};

// The cart's frame in the world: x towards its left, y towards its roof,
// z forward, at its position.
glm::mat4 cart_frame(const render_cart& cart);

// The cart of `model` under the middle of its seat at `position` (XZ),
// facing `yaw`, tilted to the ground under its four wheels and lifted so no
// tyre is nearer the ground than a small clearance.
render_cart cart_on_ground(const glm::vec3& position, float yaw, const prop_model& model,
                           const std::function<float(const glm::vec3&)>& ground_height);

// The cart of `model` with its frame at `position` turned as `orientation`
// (x towards its left, y its roof, z its front: physics/cart_fall.h), then
// raised or lowered until the lowest of everything drawn of it is on the
// ground (its canopy and body stand out beyond the physics box).
render_cart cart_rolled(const glm::vec3& position, const glm::quat& orientation, const prop_model& model,
                        const std::function<float(const glm::vec3&)>& ground_height);

// Where the driver holds `cart`'s steering wheel, in the world: the left
// hand at ten o'clock and the right at two, each `to_top` of the way round
// from there to twelve, on the rim as it is turned. Each is a point on the
// rim tube's middle, the way out from the hub there, that way with the wheel
// held straight, the way the wheel's face looks (towards the driver), the
// hub, the wheel's radius and the tube's.
struct cart_wheel_grip {
    glm::vec3 point{0.0f};
    glm::vec3 outward{0.0f};
    glm::vec3 straight_outward{0.0f};
    glm::vec3 towards_driver{0.0f};
    glm::vec3 hub{0.0f};
    float wheel_radius = 0.0f;
    float rim_radius = 0.0f;
};
std::array<cart_wheel_grip, 2> cart_wheel_grips(const render_cart& cart, const prop_model& model,
                                                const std::array<float, 2>& to_top = {});

// Where a golfer at `chest` takes hold of `cart`'s roof with hands `spacing`
// apart: the two points of an edge of its roof (its model's roof_left_front
// and roof_right_rear corners), centred on its point nearest `chest`, left
// then right as seen from there. The edge is the one nearest `chest`, or with
// `lowest` the lowest, which a tipped cart is lifted by.
std::array<glm::vec3, 2> cart_roof_grips(const render_cart& cart, const prop_model& model, const glm::vec3& chest, float spacing,
                                         bool lowest);

// How many dot columns `model`'s radio display holds at `rows` dots tall,
// with a dot's margin all round.
int radio_face_columns(const prop_model& model, int rows);

// In `colors`' cart paint for its owner, with its radio's face when it has
// one; without its rear-view glass when that is drawn on its own.
void append_cart_model(prop_batch& batch, const render_cart& cart, const prop_model& model, const scene_colors& colors,
                       bool with_mirror_glass = true);
// The rear-view glass of `model` on `cart` alone (renderer/cart_mirror.h).
inline constexpr const char* mirror_glass_tag = "mirror_glass";
void append_mirror_glass(prop_batch& batch, const render_cart& cart, const prop_model& model);
// A golfer's bag and cart paint colours.
glm::vec3 bag_paint_color(const figure_colors& colors, const gear_paint& paint);
glm::vec3 cart_paint_color(const figure_colors& colors, const gear_paint& paint);
std::size_t cart_vertex_count(const prop_model& model);
