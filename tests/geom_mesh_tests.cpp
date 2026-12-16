#include <cmath>
#include <stdexcept>

#include "geom/mesh.hpp"
#include "test_framework.hpp"

using ultrasimple::geom::make_box;
using ultrasimple::geom::Mesh;
using ultrasimple::geom::Vertex;

namespace {

struct Bounds {
    float min[3] = {1e30f, 1e30f, 1e30f};
    float max[3] = {-1e30f, -1e30f, -1e30f};
};

Bounds bounds_of(const Mesh& mesh) {
    Bounds bounds;
    for (const Vertex& vertex : mesh.vertices) {
        for (int axis = 0; axis < 3; ++axis) {
            bounds.min[axis] = std::fmin(bounds.min[axis], vertex.position[axis]);
            bounds.max[axis] = std::fmax(bounds.max[axis], vertex.position[axis]);
        }
    }
    return bounds;
}

struct Triangle {
    const Vertex* a;
    const Vertex* b;
    const Vertex* c;
};

Triangle triangle(const Mesh& mesh, std::size_t index) {
    return {&mesh.vertices[mesh.indices[index * 3]], &mesh.vertices[mesh.indices[index * 3 + 1]],
            &mesh.vertices[mesh.indices[index * 3 + 2]]};
}

void cross(const float u[3], const float v[3], double out[3]) {
    out[0] = static_cast<double>(u[1]) * v[2] - static_cast<double>(u[2]) * v[1];
    out[1] = static_cast<double>(u[2]) * v[0] - static_cast<double>(u[0]) * v[2];
    out[2] = static_cast<double>(u[0]) * v[1] - static_cast<double>(u[1]) * v[0];
}

}  // namespace

TEST(a_box_has_24_vertices_and_12_triangles) {
    const Mesh mesh = make_box(1, 1, 1);
    CHECK(mesh.vertices.size() == 24);
    CHECK(mesh.indices.size() == 36);
    for (const auto index : mesh.indices) {
        CHECK(index < mesh.vertices.size());
    }
}

TEST(box_axes_are_width_x_depth_y_height_z) {
    // Arguments are in the stored order: width, height, depth.
    const Bounds bounds = bounds_of(make_box(2, 3, 4));
    CHECK_NEAR(bounds.min[0], 0.0, 1e-6);
    CHECK_NEAR(bounds.min[1], 0.0, 1e-6);
    CHECK_NEAR(bounds.min[2], 0.0, 1e-6);
    CHECK_NEAR(bounds.max[0], 2.0, 1e-6);  // width
    CHECK_NEAR(bounds.max[1], 4.0, 1e-6);  // depth
    CHECK_NEAR(bounds.max[2], 3.0, 1e-6);  // height
}

TEST(box_triangles_wind_counter_clockwise_from_outside) {
    const Mesh mesh = make_box(2, 3, 4);
    double volume = 0.0;
    for (std::size_t i = 0; i < mesh.indices.size() / 3; ++i) {
        const Triangle t = triangle(mesh, i);
        double c[3];
        cross(t.b->position.data(), t.c->position.data(), c);
        volume += (t.a->position[0] * c[0] + t.a->position[1] * c[1] + t.a->position[2] * c[2]) / 6.0;
    }
    CHECK_NEAR(volume, 24.0, 1e-5);
}

TEST(box_normals_are_unit_and_match_the_faces) {
    const Mesh mesh = make_box(2, 3, 4);
    for (std::size_t i = 0; i < mesh.indices.size() / 3; ++i) {
        const Triangle t = triangle(mesh, i);
        float u[3];
        float v[3];
        for (int axis = 0; axis < 3; ++axis) {
            u[axis] = t.b->position[axis] - t.a->position[axis];
            v[axis] = t.c->position[axis] - t.a->position[axis];
        }
        double n[3];
        cross(u, v, n);
        const double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        CHECK(length > 0.0);
        for (const Vertex* vertex : {t.a, t.b, t.c}) {
            const double dot =
                (n[0] * vertex->normal[0] + n[1] * vertex->normal[1] + n[2] * vertex->normal[2]) /
                length;
            CHECK_NEAR(dot, 1.0, 1e-6);
            const double normal_length =
                std::sqrt(vertex->normal[0] * vertex->normal[0] +
                          vertex->normal[1] * vertex->normal[1] +
                          vertex->normal[2] * vertex->normal[2]);
            CHECK_NEAR(normal_length, 1.0, 1e-6);
        }
    }
}

TEST(a_zero_dimension_gives_a_flat_mesh) {
    const Mesh mesh = make_box(0, 1, 1);
    CHECK(mesh.vertices.size() == 24);
    const Bounds bounds = bounds_of(mesh);
    CHECK_NEAR(bounds.max[0] - bounds.min[0], 0.0, 1e-9);
}

TEST(a_negative_dimension_is_rejected) {
    bool caught = false;
    try {
        (void)make_box(1, -1, 1);
    } catch (const std::invalid_argument&) {
        caught = true;
    }
    CHECK(caught);
}
