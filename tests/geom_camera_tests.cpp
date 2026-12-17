#include <cmath>
#include <numbers>

#include "geom/bounds.hpp"
#include "geom/camera.hpp"
#include "geom/math.hpp"
#include "test_framework.hpp"

using ultrasimple::geom::Bounds;
using ultrasimple::geom::Camera;
using ultrasimple::geom::length;
using ultrasimple::geom::Mat4;
using ultrasimple::geom::Vec3;
using ultrasimple::geom::View;

namespace {

Bounds box(double size, double offset) {
    Bounds bounds;
    bounds.include({offset, offset, offset});
    bounds.include({offset + size, offset + 2 * size, offset + 3 * size});
    return bounds;
}

Vec3 ndc(const View& view, const Vec3& world, double& w) {
    const Mat4 combined = view.projection * view.view;
    const double x = combined.at(0, 0) * world.x + combined.at(0, 1) * world.y +
                     combined.at(0, 2) * world.z + combined.at(0, 3);
    const double y = combined.at(1, 0) * world.x + combined.at(1, 1) * world.y +
                     combined.at(1, 2) * world.z + combined.at(1, 3);
    const double z = combined.at(2, 0) * world.x + combined.at(2, 1) * world.y +
                     combined.at(2, 2) * world.z + combined.at(2, 3);
    w = combined.at(3, 0) * world.x + combined.at(3, 1) * world.y + combined.at(3, 2) * world.z +
        combined.at(3, 3);
    return {x / w, y / w, z / w};
}

void check_all_corners_visible(const Camera& camera, const Bounds& bounds, double aspect) {
    const View view = camera.view(aspect);
    for (const double x : {bounds.min.x, bounds.max.x}) {
        for (const double y : {bounds.min.y, bounds.max.y}) {
            for (const double z : {bounds.min.z, bounds.max.z}) {
                double w = 0.0;
                const Vec3 point = ndc(view, {x, y, z}, w);
                CHECK(w > 0.0);
                CHECK(std::abs(point.x) <= 1.0);
                CHECK(std::abs(point.y) <= 1.0);
                CHECK(point.z >= -1.0 && point.z <= 1.0);
            }
        }
    }
}

}  // namespace

TEST(a_fitted_camera_looks_at_the_middle_from_above) {
    const Bounds bounds = box(2.0, 1.0);
    const Camera camera = Camera::fitted(bounds, 1.5);
    CHECK_NEAR(camera.target().x, bounds.center().x, 1e-12);
    CHECK_NEAR(camera.target().y, bounds.center().y, 1e-12);
    CHECK_NEAR(camera.target().z, bounds.center().z, 1e-12);
    CHECK(camera.eye().z > camera.target().z);
    const Vec3 in_camera = camera.view(1.5).view.transform_point(camera.target());
    CHECK_NEAR(in_camera.x, 0.0, 1e-9);
    CHECK_NEAR(in_camera.y, 0.0, 1e-9);
    CHECK_NEAR(in_camera.z, -camera.distance(), 1e-9);
}

TEST(a_box_of_any_size_fits_whatever_the_window_shape) {
    for (const double aspect : {0.5, 1.0, 1.6, 3.0}) {
        for (const auto& bounds : {box(0.001, 0.0), box(1.0, -50.0), box(10000.0, 5000.0)}) {
            check_all_corners_visible(Camera::fitted(bounds, aspect), bounds, aspect);
        }
    }
}

TEST(orbiting_keeps_the_distance_and_keeps_the_target_in_the_middle) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const double distance = camera.distance();
    for (int step = 0; step < 20; ++step) {
        camera.orbit(37.0, 11.0);
        CHECK_NEAR(length(camera.eye() - camera.target()), distance, 1e-9);
        const Vec3 in_camera = camera.view(1.0).view.transform_point(camera.target());
        CHECK_NEAR(in_camera.x, 0.0, 1e-9);
        CHECK_NEAR(in_camera.y, 0.0, 1e-9);
    }
}

TEST(orbiting_never_rolls_the_camera) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    for (int step = 0; step < 30; ++step) {
        camera.orbit(53.0, 7.0);
        const Vec3 up = camera.view(1.0).view.transform_direction({0, 0, 1});
        CHECK_NEAR(up.x, 0.0, 1e-9);  // world up stays vertical on the screen
        CHECK(up.y > 0.0);
    }
}

TEST(horizontal_orbit_turns_about_the_vertical_axis_through_the_target) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const Vec3 before = camera.eye() - camera.target();
    camera.orbit(90.0, 0.0);
    const Vec3 after = camera.eye() - camera.target();
    CHECK_NEAR(after.z, before.z, 1e-9);
    // A quarter turn counter-clockwise seen from above takes (x, y) to (-y, x).
    CHECK_NEAR(after.x, -before.y, 1e-9);
    CHECK_NEAR(after.y, before.x, 1e-9);
}

TEST(vertical_orbit_stops_just_short_of_straight_up_and_down) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    camera.orbit(0.0, 500.0);
    CHECK_NEAR(camera.elevation_degrees(), 89.0, 1e-12);
    camera.orbit(0.0, -1000.0);
    CHECK_NEAR(camera.elevation_degrees(), -89.0, 1e-12);
    const Vec3 up = camera.view(1.0).view.transform_direction({0, 0, 1});
    CHECK(std::isfinite(up.x) && std::isfinite(up.y));
}

TEST(the_azimuth_stays_within_half_a_turn) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    camera.orbit(1000.0, 0.0);
    CHECK(std::abs(camera.azimuth_degrees()) <= 180.0);
}

TEST(panning_carries_the_scene_with_the_pointer) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const Mat4 view_before = camera.view(1.0).view;
    const Vec3 target_before = camera.target();
    const double per_pixel =
        2.0 * camera.distance() * std::tan(Camera::kFieldOfViewDegrees * std::numbers::pi / 360.0) /
        800.0;

    camera.pan(100.0, 0.0, 800.0);
    Vec3 moved = view_before.transform_direction(camera.target() - target_before);
    CHECK_NEAR(moved.x, -100.0 * per_pixel, 1e-9);  // target left, so the scene goes right
    CHECK_NEAR(moved.y, 0.0, 1e-9);
    CHECK_NEAR(moved.z, 0.0, 1e-9);

    const Vec3 target_middle = camera.target();
    camera.pan(0.0, 50.0, 800.0);  // pointer down: the scene goes down, the target up
    moved = view_before.transform_direction(camera.target() - target_middle);
    CHECK_NEAR(moved.x, 0.0, 1e-9);
    CHECK_NEAR(moved.y, 50.0 * per_pixel, 1e-9);
    CHECK_NEAR(moved.z, 0.0, 1e-9);
}

TEST(panning_moves_the_camera_and_the_target_together) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const Vec3 offset = camera.eye() - camera.target();
    camera.pan(-240.0, 130.0, 900.0);
    const Vec3 after = camera.eye() - camera.target();
    CHECK_NEAR(after.x, offset.x, 1e-9);
    CHECK_NEAR(after.y, offset.y, 1e-9);
    CHECK_NEAR(after.z, offset.z, 1e-9);
}

TEST(panning_without_a_window_height_does_nothing) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const Vec3 target = camera.target();
    camera.pan(10.0, 10.0, 0.0);
    CHECK_NEAR(camera.target().x, target.x, 1e-15);
}

TEST(zooming_scales_the_distance_and_keeps_the_target) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    const double distance = camera.distance();
    const Vec3 target = camera.target();
    camera.zoom(0.5);
    CHECK_NEAR(camera.distance(), distance * 0.5, 1e-12);
    camera.zoom(4.0);
    CHECK_NEAR(camera.distance(), distance * 2.0, 1e-12);
    CHECK_NEAR(camera.target().x, target.x, 1e-15);
    CHECK_NEAR(camera.target().y, target.y, 1e-15);
    CHECK_NEAR(camera.target().z, target.z, 1e-15);
}

TEST(zoom_stops_at_a_nearest_and_a_farthest_distance) {
    Camera camera = Camera::fitted(box(3.0, 0.0), 1.0);
    camera.zoom(1e-12);
    CHECK(camera.distance() > 0.0);
    CHECK_NEAR(camera.distance(), camera.min_distance(), 1e-15);
    camera.zoom(1e12);
    CHECK_NEAR(camera.distance(), camera.max_distance(), 1e-9);
    camera.zoom(-1.0);  // nonsense is ignored
    CHECK_NEAR(camera.distance(), camera.max_distance(), 1e-9);
}

TEST(the_whole_scene_stays_between_the_clip_planes_when_zoomed_out) {
    const Bounds bounds = box(10.0, 100.0);
    Camera camera = Camera::fitted(bounds, 1.0);
    camera.zoom(30.0);
    const View view = camera.view(1.0);
    for (const double x : {bounds.min.x, bounds.max.x}) {
        for (const double z : {bounds.min.z, bounds.max.z}) {
            double w = 0.0;
            const Vec3 point = ndc(view, {x, bounds.min.y, z}, w);
            CHECK(w > 0.0);
            CHECK(point.z >= -1.0 && point.z <= 1.0);
        }
    }
}

TEST(fit_brings_a_panned_and_zoomed_camera_back_and_keeps_the_direction) {
    const Bounds bounds = box(3.0, 0.0);
    Camera camera = Camera::fitted(bounds, 1.0);
    const double fitted_distance = camera.distance();
    camera.orbit(70.0, -20.0);
    camera.pan(300.0, -200.0, 800.0);
    camera.zoom(0.2);
    const double azimuth = camera.azimuth_degrees();
    const double elevation = camera.elevation_degrees();

    camera.fit(bounds, 1.0);
    CHECK_NEAR(camera.azimuth_degrees(), azimuth, 1e-12);
    CHECK_NEAR(camera.elevation_degrees(), elevation, 1e-12);
    CHECK_NEAR(camera.distance(), fitted_distance, 1e-9);
    CHECK_NEAR(camera.target().x, bounds.center().x, 1e-12);
    check_all_corners_visible(camera, bounds, 1.0);
}

TEST(reset_also_returns_to_the_default_direction) {
    const Bounds bounds = box(3.0, 0.0);
    const Camera fresh = Camera::fitted(bounds, 1.0);
    Camera camera = fresh;
    camera.orbit(70.0, -50.0);
    camera.reset(bounds, 1.0);
    CHECK_NEAR(camera.azimuth_degrees(), fresh.azimuth_degrees(), 1e-12);
    CHECK_NEAR(camera.elevation_degrees(), fresh.elevation_degrees(), 1e-12);
}

TEST(a_camera_without_bounds_looks_at_a_small_default_scene) {
    const Camera camera = Camera::fitted(Bounds{}, 1.0);
    CHECK(camera.distance() > 0.0);
    CHECK_NEAR(camera.target().x, 0.0, 1e-15);
}
