#pragma once

// A cart's rear-view mirror: its model's `mirror_glass` panel, which shows the
// real scene through a plane mirror (renderer/plane_mirror.h), as the ponds
// do. One glass is captured per view: the nearest within its model's
// `mirror_reach` whose reflecting face the eye is in front of. Every other
// glass is drawn in its lit colour. GL-free.

#include "game/prop_loader.h"
#include "renderer/cart_batch.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

struct cart_mirror {
    std::size_t cart = 0;  // into the carts it was found among
    glm::vec4 plane{0.0f};  // its normal out of the glass's face
    std::array<glm::vec3, 4> corners{};
    float reflectance = 0.0f;  // the model's mirror_reflectance
};

// `model`'s glass on `cart`, in the world.
cart_mirror cart_mirror_glass(const render_cart& cart, const prop_model& model);
// The glass captured from `eye`, nullopt when none is near enough and faced.
std::optional<cart_mirror> nearest_cart_mirror(const std::vector<render_cart>& carts, const prop_catalog& props,
                                               const glm::vec3& eye);
// The picture rectangle (u0, v0, u1, v1) the glass covers in `view_proj`,
// nullopt when none of it shows; the whole picture when only some corners are behind the eye.
std::optional<glm::vec4> cart_mirror_coverage(const cart_mirror& mirror, const glm::mat4& view_proj);
