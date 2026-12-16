#version 330 core

#include "guarded.glsl"

// Hole signs: boards and posts, already in world space.

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec3 a_color;
layout(location = 3) in vec2 a_uv;
layout(location = 4) in float a_textured;

uniform mat4 u_view_proj;
uniform mat4 u_model;

out vec3 v_normal;
out vec3 v_color;
out vec2 v_uv;
out float v_textured;
out vec3 v_world;

void main() {
    vec4 world = u_model * vec4(a_pos, 1.0);
    gl_Position = u_view_proj * world;
    v_normal = unit_or(mat3(u_model) * a_normal, vec3(0.0, 1.0, 0.0));
    v_color = a_color;
    v_uv = a_uv;
    v_textured = a_textured;
    v_world = world.xyz;
}
