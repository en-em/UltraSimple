#pragma once

#include <array>
#include <cmath>

namespace ultrasimple::geom {

struct Vec3 {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

[[nodiscard]] inline Vec3 operator+(const Vec3& a, const Vec3& b) noexcept {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

[[nodiscard]] inline Vec3 operator-(const Vec3& a, const Vec3& b) noexcept {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

[[nodiscard]] inline Vec3 operator*(const Vec3& a, double factor) noexcept {
    return {a.x * factor, a.y * factor, a.z * factor};
}

[[nodiscard]] inline double dot(const Vec3& a, const Vec3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] inline Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

[[nodiscard]] inline double length(const Vec3& v) noexcept { return std::sqrt(dot(v, v)); }

// The vector scaled to length 1; the zero vector stays zero.
[[nodiscard]] inline Vec3 normalized(const Vec3& v) noexcept {
    const double size = length(v);
    return size > 0.0 ? v * (1.0 / size) : Vec3{};
}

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

    // A view matrix: the camera sits at `eye`, looks at `target`, and `up`
    // says which way is up. Camera space looks down its negative Z axis.
    [[nodiscard]] static Mat4 look_at(const Vec3& eye, const Vec3& target, const Vec3& up);

    // An OpenGL perspective projection (clip space from -1 to 1 in depth).
    // `fov_y_degrees` is the full vertical angle of view; `aspect` is width
    // over height.
    [[nodiscard]] static Mat4 perspective(double fov_y_degrees, double aspect, double near_plane,
                                          double far_plane);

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
