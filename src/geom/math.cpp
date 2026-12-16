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
