#include "geom/mesh.hpp"

#include <stdexcept>

namespace ultrasimple::geom {
namespace {

using Corner = std::array<float, 3>;

void add_face(Mesh& mesh, const Corner& a, const Corner& b, const Corner& c, const Corner& d,
              const Corner& normal) {
    const auto base = static_cast<std::uint32_t>(mesh.vertices.size());
    for (const Corner& corner : {a, b, c, d}) {
        mesh.vertices.push_back(Vertex{corner, normal});
    }
    for (const std::uint32_t offset : {0u, 1u, 2u, 0u, 2u, 3u}) {
        mesh.indices.push_back(base + offset);
    }
}

}  // namespace

Mesh make_box(double width, double height, double depth) {
    if (width < 0.0 || height < 0.0 || depth < 0.0) {
        throw std::invalid_argument("box dimensions must not be negative");
    }

    const auto w = static_cast<float>(width);   // along X
    const auto d = static_cast<float>(depth);   // along Y
    const auto h = static_cast<float>(height);  // along Z

    Mesh mesh;
    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);

    add_face(mesh, {w, 0, 0}, {w, d, 0}, {w, d, h}, {w, 0, h}, {1, 0, 0});    // +X
    add_face(mesh, {0, 0, 0}, {0, 0, h}, {0, d, h}, {0, d, 0}, {-1, 0, 0});   // -X
    add_face(mesh, {0, d, 0}, {0, d, h}, {w, d, h}, {w, d, 0}, {0, 1, 0});    // +Y
    add_face(mesh, {0, 0, 0}, {w, 0, 0}, {w, 0, h}, {0, 0, h}, {0, -1, 0});   // -Y
    add_face(mesh, {0, 0, h}, {w, 0, h}, {w, d, h}, {0, d, h}, {0, 0, 1});    // +Z
    add_face(mesh, {0, 0, 0}, {0, d, 0}, {w, d, 0}, {w, 0, 0}, {0, 0, -1});   // -Z
    return mesh;
}

}  // namespace ultrasimple::geom
