#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace ultrasimple::geom {

struct Vertex {
    std::array<float, 3> position{};
    std::array<float, 3> normal{};
};

// An indexed triangle mesh. Triangles are counter-clockwise seen from outside.
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};

// A box with the dimensions in the order the model stores them (width, height,
// depth). Z is up, so the box fills [0, width] along X, [0, depth] along Y and
// [0, height] along Z: its position is the corner with the smallest
// coordinates. 24 vertices (four per face, flat normals) and 12 triangles.
// A zero dimension gives a flat mesh; a negative one throws
// std::invalid_argument.
[[nodiscard]] Mesh make_box(double width, double height, double depth);

}  // namespace ultrasimple::geom
