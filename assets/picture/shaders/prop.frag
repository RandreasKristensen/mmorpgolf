#version 330 core

#include "guarded.glsl"
#include "lighting.glsl"
#include "shadow_map_light.glsl"

// A model's piece lit where it is in the world: the sun on the side facing
// it, less what the shadow map takes away, the sky and the ground's bounce,
// the night lights on the side facing them, and never below the glow floor
// its part names. A thin panel is lit on the side facing the camera. A
// captured rear-view glass shows its mirror instead.
// renderer/prop_light.h is the same sum on the CPU, for tests.

in vec3 v_world;
in vec3 v_normal;
flat in vec3 v_color;
flat in float v_alpha;
flat in float v_glow;
in vec3 v_shadow;

// While 1, the piece is the rear-view glass captured this view
// (renderer/cart_mirror.h): it shows the mirrored scene where this point's
// reflection lands, a share of it, already hazed along its whole path.
uniform int u_mirror;
uniform sampler2D u_mirror_image;
uniform mat4 u_mirror_view_proj;
uniform vec4 u_mirror_range;
uniform float u_mirror_reflectance;

out vec4 frag_color;

void main() {
    if (u_mirror == 1) {
        vec4 clip = u_mirror_view_proj * vec4(v_world, 1.0);
        vec2 uv = clamp(clip.xy / clip.w * 0.5 + 0.5, u_mirror_range.xy, u_mirror_range.zw);
        frag_color = vec4(texture(u_mirror_image, uv).rgb * u_mirror_reflectance, 1.0);
        return;
    }
    vec3 n = unit_or(v_normal, vec3(0.0, 1.0, 0.0));
    if (dot(n, haze_eye.xyz - v_world) < 0.0) {
        n = -n;
    }
    vec3 light = surface_light(n, 1.0, shadow_map_light(v_shadow)) + local_light(v_world, n);
    frag_color = vec4(hazed(v_color * max(light, vec3(v_glow)), v_world), v_alpha);
}
