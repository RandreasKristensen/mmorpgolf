#include "renderer/primitive_mesh.h"

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>
#include <cstddef>

namespace {

void append_mesh_vertex(std::vector<float>& vertices, const glm::vec3 position, const glm::vec3 normal) {
    vertices.insert(vertices.end(), {
        position.x, position.y, position.z,
        normal.x, normal.y, normal.z
    });
}

void append_sphere_vertex(std::vector<float>& vertices, const glm::vec3 normal) {
    constexpr float radius = 1.0f;
    append_mesh_vertex(vertices, normal * radius, normal);
}
}

std::vector<float> make_sphere_vertices(const int latitude_segments, const int longitude_segments) {
    std::vector<float> vertices;
    vertices.reserve(static_cast<std::size_t>(latitude_segments) *
                     static_cast<std::size_t>(longitude_segments) * 36);

    for (int lat = 0; lat < latitude_segments; ++lat) {
        const float theta0 = glm::pi<float>() * static_cast<float>(lat) / static_cast<float>(latitude_segments);
        const float theta1 = glm::pi<float>() * static_cast<float>(lat + 1) / static_cast<float>(latitude_segments);

        for (int lon = 0; lon < longitude_segments; ++lon) {
            const float phi0 = 2.0f * glm::pi<float>() * static_cast<float>(lon) / static_cast<float>(longitude_segments);
            const float phi1 = 2.0f * glm::pi<float>() * static_cast<float>(lon + 1) / static_cast<float>(longitude_segments);

            const glm::vec3 p00(std::sin(theta0) * std::cos(phi0), std::cos(theta0), std::sin(theta0) * std::sin(phi0));
            const glm::vec3 p01(std::sin(theta0) * std::cos(phi1), std::cos(theta0), std::sin(theta0) * std::sin(phi1));
            const glm::vec3 p10(std::sin(theta1) * std::cos(phi0), std::cos(theta1), std::sin(theta1) * std::sin(phi0));
            const glm::vec3 p11(std::sin(theta1) * std::cos(phi1), std::cos(theta1), std::sin(theta1) * std::sin(phi1));

            append_sphere_vertex(vertices, p00);
            append_sphere_vertex(vertices, p10);
            append_sphere_vertex(vertices, p11);

            append_sphere_vertex(vertices, p00);
            append_sphere_vertex(vertices, p11);
            append_sphere_vertex(vertices, p01);
        }
    }

    return vertices;
}

std::vector<float> make_cylinder_vertices(const int segments) {
    std::vector<float> vertices;
    vertices.reserve(static_cast<std::size_t>(segments) * 72);

    for (int i = 0; i < segments; ++i) {
        const float a0 = 2.0f * glm::pi<float>() * static_cast<float>(i) / static_cast<float>(segments);
        const float a1 = 2.0f * glm::pi<float>() * static_cast<float>(i + 1) / static_cast<float>(segments);
        const glm::vec3 n0(std::cos(a0), 0.0f, std::sin(a0));
        const glm::vec3 n1(std::cos(a1), 0.0f, std::sin(a1));
        const glm::vec3 p00(n0.x, 0.0f, n0.z);
        const glm::vec3 p01(n1.x, 0.0f, n1.z);
        const glm::vec3 p10(n0.x, 1.0f, n0.z);
        const glm::vec3 p11(n1.x, 1.0f, n1.z);

        append_mesh_vertex(vertices, p00, n0);
        append_mesh_vertex(vertices, p01, n1);
        append_mesh_vertex(vertices, p11, n1);
        append_mesh_vertex(vertices, p00, n0);
        append_mesh_vertex(vertices, p11, n1);
        append_mesh_vertex(vertices, p10, n0);

        append_mesh_vertex(vertices, glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f));
        append_mesh_vertex(vertices, p01, glm::vec3(0.0f, -1.0f, 0.0f));
        append_mesh_vertex(vertices, p00, glm::vec3(0.0f, -1.0f, 0.0f));

        append_mesh_vertex(vertices, glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        append_mesh_vertex(vertices, p10, glm::vec3(0.0f, 1.0f, 0.0f));
        append_mesh_vertex(vertices, p11, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    return vertices;
}

std::vector<float> make_dome_vertices(const int latitude_segments, const int longitude_segments) {
    // The sphere's upper half and the disc closing it, turned so its pole is
    // at -z: (x, y, z) to (x, z, -y), a rotation, so the winding holds.
    std::vector<float> upper;
    const std::vector<float> sphere = make_sphere_vertices(2 * latitude_segments, longitude_segments);
    const std::size_t half = sphere.size() / 2;
    upper.assign(sphere.begin(), sphere.begin() + static_cast<std::ptrdiff_t>(half));
    const glm::vec3 down(0.0f, -1.0f, 0.0f);
    for (int lon = 0; lon < longitude_segments; ++lon) {
        const float phi0 = 2.0f * glm::pi<float>() * static_cast<float>(lon) / static_cast<float>(longitude_segments);
        const float phi1 = 2.0f * glm::pi<float>() * static_cast<float>(lon + 1) / static_cast<float>(longitude_segments);
        append_mesh_vertex(upper, glm::vec3(0.0f), down);
        append_mesh_vertex(upper, glm::vec3(std::cos(phi1), 0.0f, std::sin(phi1)), down);
        append_mesh_vertex(upper, glm::vec3(std::cos(phi0), 0.0f, std::sin(phi0)), down);
    }
    std::vector<float> vertices;
    vertices.reserve(upper.size());
    for (std::size_t i = 0; i + 5 < upper.size(); i += 6) {
        append_mesh_vertex(vertices, glm::vec3(upper[i], upper[i + 2], -upper[i + 1]),
                           glm::vec3(upper[i + 3], upper[i + 5], -upper[i + 4]));
    }
    return vertices;
}

std::vector<float> make_torus_vertices(const int ring_segments, const int tube_segments) {
    std::vector<float> vertices;
    vertices.reserve(static_cast<std::size_t>(ring_segments) * static_cast<std::size_t>(tube_segments) * 36);
    // At `ring` round the ring and `tube` round the tube (0 outward, then up).
    const auto vertex = [&vertices](const float ring, const float tube) {
        const glm::vec3 out(std::cos(ring), 0.0f, std::sin(ring));
        append_mesh_vertex(vertices, out, out * std::cos(tube) + glm::vec3(0.0f, std::sin(tube), 0.0f));
    };
    for (int i = 0; i < ring_segments; ++i) {
        const float r0 = 2.0f * glm::pi<float>() * static_cast<float>(i) / static_cast<float>(ring_segments);
        const float r1 = 2.0f * glm::pi<float>() * static_cast<float>(i + 1) / static_cast<float>(ring_segments);
        for (int j = 0; j < tube_segments; ++j) {
            const float t0 = 2.0f * glm::pi<float>() * static_cast<float>(j) / static_cast<float>(tube_segments);
            const float t1 = 2.0f * glm::pi<float>() * static_cast<float>(j + 1) / static_cast<float>(tube_segments);
            // Wound as the cylinder's and sphere's sides are.
            vertex(r0, t0);
            vertex(r1, t1);
            vertex(r0, t1);
            vertex(r0, t0);
            vertex(r1, t0);
            vertex(r1, t1);
        }
    }
    return vertices;
}

std::vector<float> make_xy_quad_vertices() {
    std::vector<float> vertices;
    const glm::vec3 normal(0.0f, 0.0f, 1.0f);
    for (const glm::vec3& corner : {glm::vec3(-1.0f, -1.0f, 0.0f), glm::vec3(1.0f, -1.0f, 0.0f), glm::vec3(1.0f, 1.0f, 0.0f),
                                    glm::vec3(-1.0f, -1.0f, 0.0f), glm::vec3(1.0f, 1.0f, 0.0f), glm::vec3(-1.0f, 1.0f, 0.0f)}) {
        append_mesh_vertex(vertices, corner, normal);
    }
    return vertices;
}

std::vector<float> make_xz_quad_vertices() {
    std::vector<float> vertices;
    const glm::vec3 normal(0.0f, 1.0f, 0.0f);
    for (const glm::vec3& corner : {glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(-1.0f, 0.0f, 1.0f), glm::vec3(1.0f, 0.0f, 1.0f),
                                    glm::vec3(-1.0f, 0.0f, -1.0f), glm::vec3(1.0f, 0.0f, 1.0f), glm::vec3(1.0f, 0.0f, -1.0f)}) {
        append_mesh_vertex(vertices, corner, normal);
    }
    return vertices;
}

std::vector<glm::vec3> mesh_positions_of(const std::vector<float>& interleaved) {
    std::vector<glm::vec3> positions;
    positions.reserve(interleaved.size() / 6);
    for (std::size_t i = 0; i + 5 < interleaved.size(); i += 6) {
        positions.emplace_back(interleaved[i], interleaved[i + 1], interleaved[i + 2]);
    }
    return positions;
}

std::vector<glm::vec3> make_cylinder_positions(const int segments) {
    return mesh_positions_of(make_cylinder_vertices(segments));
}

std::vector<glm::vec3> make_sphere_positions(const int latitude_segments, const int longitude_segments) {
    return mesh_positions_of(make_sphere_vertices(latitude_segments, longitude_segments));
}
