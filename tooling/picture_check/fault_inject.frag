#version 330 core

// A scene for mmorpgolf-picture-check --faults: every pixel u_base, but the
// one at u_at u_value, or with u_kind 1 a vector normalized from nothing, as
// the shaders once did (assets/picture/shaders/guarded.glsl).

out vec4 frag_color;

uniform vec3 u_base;
uniform vec3 u_value;
uniform vec2 u_at;  // a pixel, or -1
uniform int u_kind;
uniform float u_zero;

void main() {
    vec3 color = u_base;
    if (all(equal(ivec2(gl_FragCoord.xy), ivec2(u_at)))) {
        color = u_kind == 1 ? normalize(vec3(u_zero)) : u_value;
    }
    frag_color = vec4(color, 1.0);
}
