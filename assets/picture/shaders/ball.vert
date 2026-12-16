#version 330 core

#include "guarded.glsl"

// The ball, a sphere scaled to its drawn radius (paired with ball.frag).

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;

uniform mat4 u_mvp;
uniform mat4 u_model;

out vec3 v_normal;
out vec3 v_world;

void main() {
    v_normal = unit_or(mat3(transpose(inverse(u_model))) * a_normal, vec3(0.0, 1.0, 0.0));
    v_world = (u_model * vec4(a_pos, 1.0)).xyz;
    gl_Position = u_mvp * vec4(a_pos, 1.0);
}
