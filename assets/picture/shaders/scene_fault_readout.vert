#version 330 core

// The scene fault count's last level (at most a block, scene_fault_sum.frag's)
// summed by one vertex, which transform feedback writes to a buffer
// (renderer/scene_fault_pass.h): count, then one fault's pixel plus one.

uniform sampler2D u_below;

out vec4 v_reading;

void main() {
    ivec2 size = textureSize(u_below, 0);
    float count = 0.0;
    vec2 one = vec2(0.0);
    for (int y = 0; y < size.y; ++y) {
        for (int x = 0; x < size.x; ++x) {
            vec4 below = texelFetch(u_below, ivec2(x, y), 0);
            count += below.r;
            one = one.x > 0.0 ? one : below.gb;
        }
    }
    v_reading = vec4(count, one, 0.0);
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
