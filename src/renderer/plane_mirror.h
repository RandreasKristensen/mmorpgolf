#pragma once

// Planar mirrors, GL-free: a pond's surface (renderer/water_reflection.h) or
// a cart's rear-view glass (renderer/cart_mirror.h). A mirror is a real scene
// projection from the eye reflected through its plane, clipped to the world
// on the eye's side and cropped to the part of the picture its lookups reach
// (renderer/water_crop.h). A point on the plane projects the same through the
// mirror, so a surface finds its reflection at its own place in the picture.
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include "renderer/draw_target.h"
#include "renderer/water_crop.h"

// A plane as (unit normal, w): dot(normal, p) + w is 0 on it, positive on the
// side it reflects, the eye's.
inline glm::vec4 water_plane(const float level) { return glm::vec4(0.0f, 1.0f, 0.0f, -level); }
glm::mat4 plane_mirror(const glm::vec4& plane);
// Signed distance of `point` from `plane`, positive on its reflecting side.
float plane_side(const glm::vec4& plane, const glm::vec3& point);

// A mirror to capture (renderer/reflection_pass.h): `coverage` is the picture
// rectangle (u0, v0, u1, v1) its lookups reach; `query` an occlusion query
// issued this frame for it, or 0.
struct mirror_candidate {
    glm::vec4 plane{0.0f};
    unsigned int query = 0;
    glm::vec4 coverage{0.0f, 0.0f, 1.0f, 1.0f};
};

// `projection` is the cropped, plane-clipped one the scene is drawn with;
// `sky_projection` is the same crop without the oblique clip plane, for the sky.
// The capture viewport supersamples the crop; target carries its actual size.
struct mirror_view {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::mat4 sky_projection{1.0f};
    glm::vec3 eye{0.0f};
    glm::vec4 plane{0.0f};
    reflection_crop crop;  // the texels of the quarter-scale picture this capture holds
    draw_target target;    // set by reflection_pass: the source framebuffer and supersampled viewport
};

// `crop` is a clip-space matrix applied after the projection (the identity
// captures the whole picture); the oblique clip plane is built before it.
mirror_view reflect_view(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& eye, const glm::vec4& plane,
                         const glm::mat4& crop = glm::mat4(1.0f));

// The capture as a surface samples it: `view_proj` takes the world to the
// capture's texture, `lookup_range` bounds a lookup within it.
struct mirror_image {
    glm::vec4 plane{0.0f};
    unsigned int texture = 0;
    glm::mat4 view_proj{1.0f};
    glm::vec4 lookup_range{0.0f, 0.0f, 1.0f, 1.0f};
};
