#pragma once

#include <array>

namespace ultrasimple::geom {

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// A 4x4 transformation matrix in double precision, stored column-major (the
// layout OpenGL expects). Points are column vectors: world = matrix * local.
class Mat4 {
public:
    Mat4() = default;

    [[nodiscard]] static Mat4 identity() { return Mat4(); }
    [[nodiscard]] static Mat4 translation(const Vec3& offset);

    // Rotations about one axis, counter-clockwise seen from the positive end
    // of the axis (right-handed), in degrees.
    [[nodiscard]] static Mat4 rotation_x(double degrees);
    [[nodiscard]] static Mat4 rotation_y(double degrees);
    [[nodiscard]] static Mat4 rotation_z(double degrees);

    [[nodiscard]] double at(int row, int column) const noexcept {
        return values_[static_cast<std::size_t>(column * 4 + row)];
    }

    [[nodiscard]] Mat4 operator*(const Mat4& other) const noexcept;

    // A point is moved by the translation; a direction is not.
    [[nodiscard]] Vec3 transform_point(const Vec3& point) const noexcept;
    [[nodiscard]] Vec3 transform_direction(const Vec3& direction) const noexcept;

    // Column-major single precision copy, ready for a renderer.
    [[nodiscard]] std::array<float, 16> to_float() const noexcept;

private:
    void set(int row, int column, double value) noexcept {
        values_[static_cast<std::size_t>(column * 4 + row)] = value;
    }

    std::array<double, 16> values_{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

// The matrix that takes a point in a coordinate system into its parent: a
// shift, then a rotation about X, then Y, then Z (degrees), D39. As a product
// this is T(shift) * Rz * Ry * Rx, so a point is rotated about X first.
[[nodiscard]] Mat4 local_matrix(const Vec3& shift, const Vec3& rotate_degrees);

}  // namespace ultrasimple::geom
