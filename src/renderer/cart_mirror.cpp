#include "renderer/cart_mirror.h"

#include "renderer/plane_mirror.h"
#include "renderer/prop_pieces.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

namespace {
// Nearer than this in clip w, a corner cannot be projected into the picture.
constexpr float smallest_corner_depth = 1.0e-4f;

// A cart model has exactly one (prop_loader checks).
const prop_part& glass_part(const prop_model& model) {
    for (const prop_part& part : model.parts) {
        if (part.tag == mirror_glass_tag) { return part; }
    }
    return model.parts.front();
}
}

cart_mirror cart_mirror_glass(const render_cart& cart, const prop_model& model) {
    cart_mirror mirror;
    mirror.reflectance = model.number("mirror_reflectance");
    for (const prop_piece& piece : prop_pieces(model, cart_frame(cart))) {
        if (piece.part->tag != mirror_glass_tag) { continue; }
        const glm::vec3 x(piece.model[0]);
        const glm::vec3 y(piece.model[1]);
        const glm::vec3 centre(piece.model[3]);
        const glm::vec3 normal = glm::normalize(glm::cross(x, y));
        mirror.plane = glm::vec4(normal, -glm::dot(normal, centre));
        mirror.corners = {centre - x - y, centre + x - y, centre + x + y, centre - x + y};
    }
    return mirror;
}

std::optional<cart_mirror> nearest_cart_mirror(const std::vector<render_cart>& carts, const prop_catalog& props,
                                               const glm::vec3& eye) {
    std::optional<cart_mirror> nearest;
    float nearest_distance = 0.0f;
    for (std::size_t i = 0; i < carts.size(); ++i) {
        const auto model = props.find(carts[i].model);
        if (model == props.end() || model->second.kind != "cart") { continue; }
        // Its glass's centre first, without placing every part.
        const glm::vec3 centre(cart_frame(carts[i]) * glm::vec4(glass_part(model->second).at, 1.0f));
        const float distance = glm::distance(centre, eye);
        if (distance > model->second.number("mirror_reach") || (nearest && distance >= nearest_distance)) { continue; }
        cart_mirror mirror = cart_mirror_glass(carts[i], model->second);
        if (plane_side(mirror.plane, eye) <= 0.0f) { continue; }
        mirror.cart = i;
        nearest = mirror;
        nearest_distance = distance;
    }
    return nearest;
}

std::optional<glm::vec4> cart_mirror_coverage(const cart_mirror& mirror, const glm::mat4& view_proj) {
    glm::vec2 low(1.0e9f);
    glm::vec2 high(-1.0e9f);
    int behind = 0;
    for (const glm::vec3& corner : mirror.corners) {
        const glm::vec4 clip = view_proj * glm::vec4(corner, 1.0f);
        if (clip.w < smallest_corner_depth) {
            ++behind;
            continue;
        }
        const glm::vec2 uv = glm::vec2(clip) / clip.w * 0.5f + 0.5f;
        low = glm::min(low, uv);
        high = glm::max(high, uv);
    }
    if (behind == static_cast<int>(mirror.corners.size())) { return std::nullopt; }
    if (behind > 0) { return glm::vec4(0.0f, 0.0f, 1.0f, 1.0f); }
    if (high.x <= 0.0f || high.y <= 0.0f || low.x >= 1.0f || low.y >= 1.0f) { return std::nullopt; }
    return glm::vec4(glm::clamp(low, glm::vec2(0.0f), glm::vec2(1.0f)), glm::clamp(high, glm::vec2(0.0f), glm::vec2(1.0f)));
}
