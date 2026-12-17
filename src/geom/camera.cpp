#include "geom/camera.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ultrasimple::geom {
namespace {

double radians(double degrees) { return degrees * std::numbers::pi / 180.0; }
double degrees(double radians_value) { return radians_value * 180.0 / std::numbers::pi; }

// The direction from the target to the camera in a freshly fitted view.
Vec3 default_direction() { return normalized({1.0, -1.0, 0.8}); }

}  // namespace

Camera::Camera() { reset(Bounds{}, 1.0); }

Camera Camera::fitted(const Bounds& bounds, double aspect) {
    Camera camera;
    camera.reset(bounds, aspect);
    return camera;
}

void Camera::fit(const Bounds& bounds, double aspect) {
    if (!(aspect > 0.0)) {
        aspect = 1.0;
    }
    scene_center_ = Vec3{};
    scene_radius_ = 0.5;
    if (bounds.valid) {
        scene_center_ = bounds.center();
        if (bounds.radius() > 0.0) {
            scene_radius_ = bounds.radius();
        }
    }
    target_ = scene_center_;

    // The bounding sphere must fit across the narrower of the two angles of view.
    const double half_vertical = radians(kFieldOfViewDegrees) / 2.0;
    const double half_angle = std::atan(std::tan(half_vertical) * std::min(1.0, aspect));
    distance_ = 1.1 * scene_radius_ / std::sin(half_angle);
}

void Camera::reset(const Bounds& bounds, double aspect) {
    const Vec3 direction = default_direction();
    azimuth_ = degrees(std::atan2(direction.y, direction.x));
    elevation_ = degrees(std::asin(direction.z));
    fit(bounds, aspect);
}

void Camera::orbit(double azimuth_degrees, double elevation_degrees) {
    azimuth_ = std::remainder(azimuth_ + azimuth_degrees, 360.0);
    elevation_ = std::clamp(elevation_ + elevation_degrees, -kMaxElevationDegrees,
                            kMaxElevationDegrees);
}

void Camera::pan(double dx_pixels, double dy_pixels, double viewport_height) {
    if (!(viewport_height > 0.0)) {
        return;
    }
    const Vec3 forward = normalized(target_ - eye());
    const Vec3 right = normalized(cross(forward, {0.0, 0.0, 1.0}));
    const Vec3 up = cross(right, forward);

    const double world_per_pixel =
        2.0 * distance_ * std::tan(radians(kFieldOfViewDegrees) / 2.0) / viewport_height;
    target_ = target_ - right * (dx_pixels * world_per_pixel) + up * (dy_pixels * world_per_pixel);
}

void Camera::zoom(double factor) {
    if (!(factor > 0.0)) {
        return;
    }
    distance_ = std::clamp(distance_ * factor, min_distance(), max_distance());
}

Vec3 Camera::eye() const {
    const double azimuth = radians(azimuth_);
    const double elevation = radians(elevation_);
    const Vec3 direction{std::cos(elevation) * std::cos(azimuth),
                         std::cos(elevation) * std::sin(azimuth), std::sin(elevation)};
    return target_ + direction * distance_;
}

View Camera::view(double aspect) const {
    if (!(aspect > 0.0)) {
        aspect = 1.0;
    }
    // Everything drawn lies within `reach` of the target.
    const double reach =
        length(target_ - scene_center_) + length(scene_center_) + 2.0 * scene_radius_;

    View result;
    result.view = Mat4::look_at(eye(), target_, {0.0, 0.0, 1.0});
    result.projection = Mat4::perspective(kFieldOfViewDegrees, aspect, 0.01 * distance_,
                                          3.0 * (distance_ + reach));
    return result;
}

}  // namespace ultrasimple::geom
