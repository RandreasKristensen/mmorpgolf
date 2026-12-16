// Arithmetic that stays finite where GLSL's does not: normalize of a zero
// vector is NaN, and so can be a vector decoded from a packed texture or
// attribute, interpolated between vertices or taken between two points that
// meet. One such scene pixel smears down its whole column in the camcorder.
// Included before anything that calls it (tests/shader_guard_tests.cpp).

// `v` at unit length, or `fallback` (unit length) where `v` has no direction.
vec3 unit_or(vec3 v, vec3 fallback) {
    return dot(v, v) > 1.0e-12 ? normalize(v) : fallback;
}

vec2 unit_or(vec2 v, vec2 fallback) {
    return dot(v, v) > 1.0e-12 ? normalize(v) : fallback;
}
