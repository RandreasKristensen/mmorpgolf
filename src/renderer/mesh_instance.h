#pragma once

// A piece of a model or a figure, placed: one of the canonical meshes
// (primitive_mesh.h) and the affine matrix that sets it in the world, with its
// colour, alpha, glow floor and, for a torus, its tube. The
// crowd (carts, bags, gear, figures, balls) is drawn as lists of these: the
// canonical meshes are uploaded once (instance_meshes.h) and a draw places
// them from the instance buffer, so no placed vertex is built or uploaded
// per frame. The functions below give the placed vertices on the CPU, for
// tests and the one geometry query (a rolled cart's lowest point). GL-free.

#include <array>
#include <cstddef>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

enum class prop_mesh {
    cylinder,  // unit cylinder, y in [0, 1]
    sphere,    // unit sphere
    quad,      // unit quad, [-1, 1] in XY
    dome,      // unit half sphere behind z = 0, closed by a flat face there facing +z
    torus      // ring of radius 1 round y in the XZ plane, its tube the instance's `tube` round
};
inline constexpr std::size_t prop_mesh_count = 5;
inline constexpr std::array<prop_mesh, prop_mesh_count> all_prop_meshes{prop_mesh::cylinder, prop_mesh::sphere, prop_mesh::quad,
                                                                         prop_mesh::dome, prop_mesh::torus};

// Uploaded straight into a GL buffer: the matrix's columns (its bottom row
// is 0, 0, 0, 1), then colour and alpha, then the glow floor (a prop's slot
// when below zero: renderer/prop_glow.h), then how far each vertex stands out
// along its canonical normal in mesh units (a torus's tube radius over its
// ring's, so any ring and tube are one mesh; 0 for every other mesh).
struct mesh_instance {
    glm::vec3 axis_x{1.0f, 0.0f, 0.0f};
    glm::vec3 axis_y{0.0f, 1.0f, 0.0f};
    glm::vec3 axis_z{0.0f, 0.0f, 1.0f};
    glm::vec3 origin{0.0f};
    glm::vec3 color{1.0f};
    float alpha = 1.0f;
    float glow = 0.0f;
    float tube = 0.0f;
};

mesh_instance make_mesh_instance(const glm::mat4& model, const glm::vec3& color, float glow, float alpha = 1.0f, float tube = 0.0f);
glm::mat4 instance_matrix(const mesh_instance& instance);

// The meshes as interleaved position.xyz + normal.xyz, in the order the
// batches' vertex lists once had them (a test or the GL side builds one).
class canonical_meshes {
public:
    canonical_meshes();
    const std::vector<float>& vertices(prop_mesh mesh) const { return meshes_[static_cast<std::size_t>(mesh)]; }
    std::size_t vertex_count(prop_mesh mesh) const { return vertices(mesh).size() / floats_per_vertex; }
    static constexpr std::size_t floats_per_vertex = 6;

private:
    std::vector<float> meshes_[prop_mesh_count];
};

// Vertex `index` of `mesh` placed by `instance`: its world position (out
// along its canonical normal by the instance's tube first), and its
// normal turned by the matrix's inverse transpose and normalized (up when the
// matrix has none).
glm::vec3 placed_position(const mesh_instance& instance, const canonical_meshes& meshes, prop_mesh mesh, std::size_t index);
glm::vec3 placed_normal(const mesh_instance& instance, const canonical_meshes& meshes, prop_mesh mesh, std::size_t index);

// The corners of `mesh`'s bounding box placed by `instance` (a quad's four, twice). How far a vertex
// moves between two placements is linear in where it lies on the mesh, so the farthest any vertex
// moves is at a corner of any box round the mesh: tracking these tracks every vertex, never less.
std::array<glm::vec3, 8> placed_corners(const mesh_instance& instance, prop_mesh mesh);
