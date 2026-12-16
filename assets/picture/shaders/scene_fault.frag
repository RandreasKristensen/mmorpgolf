#version 330 core

// The scene's pixels that are not finite, a block at a time
// (renderer/scene_fault_pass.h): r how many in this pixel's block of the
// scene, gb one of them as its scene pixel plus one (0 with none). Each pixel
// is fetched, never filtered, and tested by its bits, so neither a sampler
// nor a compiler's fast float compare can lose a NaN.

out vec4 frag_color;

uniform sampler2D u_scene;
uniform int u_block;

bool finite(vec3 c) {
    uvec3 exponent = floatBitsToUint(c) & uvec3(0x7f800000u);
    return all(notEqual(exponent, uvec3(0x7f800000u)));
}

void main() {
    ivec2 size = textureSize(u_scene, 0);
    ivec2 base = ivec2(gl_FragCoord.xy) * u_block;
    float count = 0.0;
    vec2 one = vec2(0.0);
    for (int y = 0; y < u_block; ++y) {
        for (int x = 0; x < u_block; ++x) {
            ivec2 at = base + ivec2(x, y);
            if (any(greaterThanEqual(at, size)) || finite(texelFetch(u_scene, at, 0).rgb)) {
                continue;
            }
            count += 1.0;
            one = one.x > 0.0 ? one : vec2(at + 1);
        }
    }
    frag_color = vec4(count, one, 0.0);
}
