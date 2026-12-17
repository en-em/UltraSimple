#pragma once

#include "geom/bounds.hpp"
#include "geom/math.hpp"
#include "geom/view.hpp"

namespace ultrasimple::geom {

// A turntable camera: it orbits a target point with Z always up, so it can turn
// about the vertical axis and tilt up and down but never rolls. It holds no
// OpenGL state, so it can be tested without a window.
class Camera {
public:
    static constexpr double kFieldOfViewDegrees = 45.0;
    // The tilt stops just short of straight up and down.
    static constexpr double kMaxElevationDegrees = 89.0;

    // Looks at the middle of an empty scene.
    Camera();

    // A camera that shows all of `bounds` from the default direction.
    [[nodiscard]] static Camera fitted(const Bounds& bounds, double aspect);

    // Aims at the middle of `bounds` and moves back until the whole scene fits
    // a window of the given width over height. The direction is kept.
    void fit(const Bounds& bounds, double aspect);

    // `fit`, and also back to the default direction.
    void reset(const Bounds& bounds, double aspect);

    // Turns the camera about the vertical axis through the target (azimuth,
    // counter-clockwise seen from above) and tilts it (elevation, positive
    // moves the camera up). Angles are in degrees.
    void orbit(double azimuth_degrees, double elevation_degrees);

    // Moves the target in the plane of the screen. A drag of `dx` pixels to the
    // right and `dy` pixels down carries the scene with the pointer. The window
    // is `viewport_height` pixels tall.
    void pan(double dx_pixels, double dy_pixels, double viewport_height);

    // Moves the camera towards the target (factor below 1) or away from it
    // (above 1). The distance stays within limits that follow the scene size.
    void zoom(double factor);

    [[nodiscard]] const Vec3& target() const noexcept { return target_; }
    [[nodiscard]] double distance() const noexcept { return distance_; }
    [[nodiscard]] double azimuth_degrees() const noexcept { return azimuth_; }
    [[nodiscard]] double elevation_degrees() const noexcept { return elevation_; }
    [[nodiscard]] double min_distance() const noexcept { return 0.01 * scene_radius_; }
    [[nodiscard]] double max_distance() const noexcept { return 100.0 * scene_radius_; }
    [[nodiscard]] Vec3 eye() const;

    // The view and projection for a window of the given width over height. The
    // near and far planes follow the distance and the size of the scene.
    [[nodiscard]] View view(double aspect) const;

private:
    Vec3 target_;
    double distance_ = 1.0;
    double azimuth_ = 0.0;
    double elevation_ = 0.0;
    Vec3 scene_center_;
    double scene_radius_ = 0.5;
};

}  // namespace ultrasimple::geom
