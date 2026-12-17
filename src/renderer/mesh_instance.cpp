#include "renderer/mesh_instance.h"

#include "physics/vector_math.h"
#include "renderer/primitive_mesh.h"

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

mesh_instance make_mesh_instance(const glm::mat4& model, const glm::vec3& color, const float glow, const float alpha,
                                 const float tube) {
    mesh_instance instance;
    instance.axis_x = glm::vec3(model[0]);
    instance.axis_y = glm::vec3(model[1]);
    instance.axis_z = glm::vec3(model[2]);
    instance.origin = glm::vec3(model[3]);
    instance.color = color;
    instance.alpha = alpha;
    instance.glow = glow;
    instance.tube = tube;
    return instance;
}

glm::mat4 instance_matrix(const mesh_instance& instance) {
    return glm::mat4(glm::vec4(instance.axis_x, 0.0f), glm::vec4(instance.axis_y, 0.0f), glm::vec4(instance.axis_z, 0.0f),
                     glm::vec4(instance.origin, 1.0f));
}

canonical_meshes::canonical_meshes() {
    meshes_[static_cast<std::size_t>(prop_mesh::cylinder)] = make_cylinder_vertices(primitive_cylinder_segments);
    meshes_[static_cast<std::size_t>(prop_mesh::sphere)] =
        make_sphere_vertices(primitive_sphere_latitude_segments, primitive_sphere_longitude_segments);
    meshes_[static_cast<std::size_t>(prop_mesh::quad)] = make_xy_quad_vertices();
    meshes_[static_cast<std::size_t>(prop_mesh::dome)] =
        make_dome_vertices(primitive_dome_latitude_segments, primitive_dome_longitude_segments);
    meshes_[static_cast<std::size_t>(prop_mesh::torus)] = make_torus_vertices(primitive_torus_ring_segments, primitive_torus_tube_segments);
}

glm::vec3 placed_position(const mesh_instance& instance, const canonical_meshes& meshes, const prop_mesh mesh, const std::size_t index) {
    const float* at = &meshes.vertices(mesh)[index * canonical_meshes::floats_per_vertex];
    const glm::vec3 local = glm::vec3(at[0], at[1], at[2]) + glm::vec3(at[3], at[4], at[5]) * instance.tube;
    return glm::vec3(instance_matrix(instance) * glm::vec4(local, 1.0f));
}

std::array<glm::vec3, 8> placed_corners(const mesh_instance& instance, const prop_mesh mesh) {
    // The meshes' extents (primitive_mesh.h): a cylinder's y runs 0 to 1, a quad has no depth, a dome's z runs -1 to 0,
    // a torus reaches its tube past its ring and its tube above and below.
    const bool torus = mesh == prop_mesh::torus;
    const float x = torus ? 1.0f + instance.tube : 1.0f;
    const float high_y = torus ? instance.tube : 1.0f;
    const float low_y = mesh == prop_mesh::cylinder ? 0.0f : -high_y;
    const float z = mesh == prop_mesh::quad ? 0.0f : x;
    const float high_z = mesh == prop_mesh::dome ? 0.0f : z;
    const glm::mat4 model = instance_matrix(instance);
    std::array<glm::vec3, 8> corners{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const glm::vec3 local((i & 1U) != 0U ? x : -x, (i & 2U) != 0U ? high_y : low_y, (i & 4U) != 0U ? high_z : -z);
        corners[i] = glm::vec3(model * glm::vec4(local, 1.0f));
    }
    return corners;
}

glm::vec3 placed_normal(const mesh_instance& instance, const canonical_meshes& meshes, const prop_mesh mesh, const std::size_t index) {
    const float* at = &meshes.vertices(mesh)[index * canonical_meshes::floats_per_vertex];
    const glm::mat3 normals = glm::transpose(glm::inverse(glm::mat3(instance_matrix(instance))));
    return safe_normalize(normals * glm::vec3(at[3], at[4], at[5]), world_up);
}
