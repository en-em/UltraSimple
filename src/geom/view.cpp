#include "geom/view.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ultrasimple::geom {
namespace {

constexpr double kFieldOfViewDegrees = 45.0;

}  // namespace

View default_view(const Bounds& bounds, double aspect) {
    if (!(aspect > 0.0)) {
        aspect = 1.0;
    }

    Vec3 center{};
    double radius = 0.5;
    if (bounds.valid) {
        center = bounds.center();
        radius = bounds.radius();
        if (!(radius > 0.0)) {
            radius = 0.5;
        }
    }

    // The sphere must fit across the narrower of the two angles of view.
    const double half_vertical = kFieldOfViewDegrees * std::numbers::pi / 360.0;
    const double half_angle = std::atan(std::tan(half_vertical) * std::min(1.0, aspect));
    const double distance = 1.1 * radius / std::sin(half_angle);

    const Vec3 direction = normalized({1.0, -1.0, 0.8});
    const Vec3 eye = center + direction * distance;

    View result;
    result.view = Mat4::look_at(eye, center, {0.0, 0.0, 1.0});
    result.projection = Mat4::perspective(kFieldOfViewDegrees, aspect, 0.5 * (distance - radius),
                                          2.0 * (distance + radius));
    return result;
}

}  // namespace ultrasimple::geom
