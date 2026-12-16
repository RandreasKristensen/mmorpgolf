#version 330 core

#include "guarded.glsl"
#include "tree_view.glsl"

// The shaders' guards at their edges, for mmorpgolf-picture-check --faults:
// each pixel one case, rgb its result and a the result's length.
// Rows 0..7: a tree image texel covered k = row + 1 of 255, its stored normal
// every 8-bit value 0..k each way (x = r + g (k + 1) + b (k + 1)^2), decoded
// by tree_stored_normal. Row 8: unit_or of a vector halving every 4 pixels
// across, to nothing; row 9 the same in two dimensions.

out vec4 frag_color;

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    vec3 result = vec3(0.0, 1.0, 0.0);
    if (at.y < 8) {
        int k = at.y + 1;
        int side = k + 1;
        if (at.x < side * side * side) {
            vec3 stored = vec3(at.x % side, (at.x / side) % side, at.x / (side * side)) / 255.0;
            result = tree_stored_normal(stored, float(k) / 255.0, vec3(0.0, 0.0, 1.0));
        }
    } else {
        float size = at.x >= 720 ? 0.0 : exp2(-0.25 * float(at.x));
        result = at.y == 8 ? unit_or(vec3(size, -size, 0.5 * size), vec3(0.0, 1.0, 0.0))
                           : vec3(unit_or(vec2(size, -size), vec2(0.0, 1.0)), 0.0);
    }
    frag_color = vec4(result, length(result));
}
