#version 330 core

// One level of the scene fault count's sum (renderer/scene_fault_pass.h): a
// u_block square of the level below added up, keeping the first fault found.

out vec4 frag_color;

uniform sampler2D u_below;
uniform int u_block;

void main() {
    ivec2 size = textureSize(u_below, 0);
    ivec2 base = ivec2(gl_FragCoord.xy) * u_block;
    float count = 0.0;
    vec2 one = vec2(0.0);
    for (int y = 0; y < u_block; ++y) {
        for (int x = 0; x < u_block; ++x) {
            ivec2 at = base + ivec2(x, y);
            if (any(greaterThanEqual(at, size))) {
                continue;
            }
            vec4 below = texelFetch(u_below, at, 0);
            count += below.r;
            one = one.x > 0.0 ? one : below.gb;
        }
    }
    frag_color = vec4(count, one, 0.0);
}
