#include "geom/math.hpp"

#include <cmath>
#include <numbers>

namespace ultrasimple::geom {
namespace {

double radians(double degrees) { return degrees * std::numbers::pi / 180.0; }

}  // namespace

Mat4 Mat4::translation(const Vec3& offset) {
    Mat4 result;
    result.set(0, 3, offset.x);
    result.set(1, 3, offset.y);
    result.set(2, 3, offset.z);
    return result;
}

Mat4 Mat4::rotation_x(double degrees) {
    const double c = std::cos(radians(degrees));
    const double s = std::sin(radians(degrees));
    Mat4 result;
    result.set(1, 1, c);
    result.set(1, 2, -s);
    result.set(2, 1, s);
    result.set(2, 2, c);
    return result;
}

Mat4 Mat4::rotation_y(double degrees) {
    const double c = std::cos(radians(degrees));
    const double s = std::sin(radians(degrees));
    Mat4 result;
    result.set(0, 0, c);
    result.set(0, 2, s);
    result.set(2, 0, -s);
    result.set(2, 2, c);
    return result;
}

Mat4 Mat4::rotation_z(double degrees) {
    const double c = std::cos(radians(degrees));
    const double s = std::sin(radians(degrees));
    Mat4 result;
    result.set(0, 0, c);
    result.set(0, 1, -s);
    result.set(1, 0, s);
    result.set(1, 1, c);
    return result;
}

Mat4 Mat4::look_at(const Vec3& eye, const Vec3& target, const Vec3& up) {
    const Vec3 forward = normalized(target - eye);
    const Vec3 side = normalized(cross(forward, up));
    const Vec3 true_up = cross(side, forward);

    Mat4 result;
    result.set(0, 0, side.x);
    result.set(0, 1, side.y);
    result.set(0, 2, side.z);
    result.set(1, 0, true_up.x);
    result.set(1, 1, true_up.y);
    result.set(1, 2, true_up.z);
    result.set(2, 0, -forward.x);
    result.set(2, 1, -forward.y);
    result.set(2, 2, -forward.z);
    result.set(0, 3, -dot(side, eye));
    result.set(1, 3, -dot(true_up, eye));
    result.set(2, 3, dot(forward, eye));
    return result;
}

Mat4 Mat4::perspective(double fov_y_degrees, double aspect, double near_plane, double far_plane) {
    const double focal = 1.0 / std::tan(radians(fov_y_degrees) / 2.0);

    Mat4 result;
    result.set(0, 0, focal / aspect);
    result.set(1, 1, focal);
    result.set(2, 2, (far_plane + near_plane) / (near_plane - far_plane));
    result.set(2, 3, 2.0 * far_plane * near_plane / (near_plane - far_plane));
    result.set(3, 2, -1.0);
    result.set(3, 3, 0.0);
    return result;
}

Mat4 Mat4::operator*(const Mat4& other) const noexcept {
    Mat4 result;
    for (int row = 0; row < 4; ++row) {
        for (int column = 0; column < 4; ++column) {
            double sum = 0.0;
            for (int k = 0; k < 4; ++k) {
                sum += at(row, k) * other.at(k, column);
            }
            result.set(row, column, sum);
        }
    }
    return result;
}

Vec3 Mat4::transform_point(const Vec3& p) const noexcept {
    return {at(0, 0) * p.x + at(0, 1) * p.y + at(0, 2) * p.z + at(0, 3),
            at(1, 0) * p.x + at(1, 1) * p.y + at(1, 2) * p.z + at(1, 3),
            at(2, 0) * p.x + at(2, 1) * p.y + at(2, 2) * p.z + at(2, 3)};
}

Vec3 Mat4::transform_direction(const Vec3& d) const noexcept {
    return {at(0, 0) * d.x + at(0, 1) * d.y + at(0, 2) * d.z,
            at(1, 0) * d.x + at(1, 1) * d.y + at(1, 2) * d.z,
            at(2, 0) * d.x + at(2, 1) * d.y + at(2, 2) * d.z};
}

std::array<float, 16> Mat4::to_float() const noexcept {
    std::array<float, 16> result{};
    for (std::size_t i = 0; i < 16; ++i) {
        result[i] = static_cast<float>(values_[i]);
    }
    return result;
}

Mat4 local_matrix(const Vec3& shift, const Vec3& rotate_degrees) {
    return Mat4::translation(shift) * Mat4::rotation_z(rotate_degrees.z) *
           Mat4::rotation_y(rotate_degrees.y) * Mat4::rotation_x(rotate_degrees.x);
}

}  // namespace ultrasimple::geom
