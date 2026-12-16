#include <cmath>

#include "geom/bounds.hpp"
#include "geom/math.hpp"
#include "geom/view.hpp"
#include "test_framework.hpp"

using ultrasimple::geom::Bounds;
using ultrasimple::geom::default_view;
using ultrasimple::geom::Mat4;
using ultrasimple::geom::Vec3;
using ultrasimple::geom::View;

namespace {

// Projects a world point to normalised device coordinates.
Vec3 project(const View& view, const Vec3& world, double& w_out) {
    const Mat4 combined = view.projection * view.view;
    const double x = combined.at(0, 0) * world.x + combined.at(0, 1) * world.y +
                     combined.at(0, 2) * world.z + combined.at(0, 3);
    const double y = combined.at(1, 0) * world.x + combined.at(1, 1) * world.y +
                     combined.at(1, 2) * world.z + combined.at(1, 3);
    const double z = combined.at(2, 0) * world.x + combined.at(2, 1) * world.y +
                     combined.at(2, 2) * world.z + combined.at(2, 3);
    w_out = combined.at(3, 0) * world.x + combined.at(3, 1) * world.y +
            combined.at(3, 2) * world.z + combined.at(3, 3);
    return {x / w_out, y / w_out, z / w_out};
}

void check_box_is_visible(double size, double offset, double aspect) {
    Bounds bounds;
    bounds.include({offset, offset, offset});
    bounds.include({offset + size, offset + 2 * size, offset + 3 * size});
    const View view = default_view(bounds, aspect);

    for (const double x : {bounds.min.x, bounds.max.x}) {
        for (const double y : {bounds.min.y, bounds.max.y}) {
            for (const double z : {bounds.min.z, bounds.max.z}) {
                double w = 0.0;
                const Vec3 ndc = project(view, {x, y, z}, w);
                CHECK(w > 0.0);
                CHECK(std::abs(ndc.x) <= 1.0);
                CHECK(std::abs(ndc.y) <= 1.0);
                CHECK(ndc.z >= -1.0 && ndc.z <= 1.0);
            }
        }
    }
}

}  // namespace

TEST(look_at_puts_the_target_straight_ahead) {
    const Mat4 view = Mat4::look_at({0, -5, 0}, {0, 0, 0}, {0, 0, 1});
    const Vec3 eye = view.transform_point({0, -5, 0});
    CHECK_NEAR(eye.x, 0.0, 1e-12);
    CHECK_NEAR(eye.y, 0.0, 1e-12);
    CHECK_NEAR(eye.z, 0.0, 1e-12);
    const Vec3 target = view.transform_point({0, 0, 0});
    CHECK_NEAR(target.x, 0.0, 1e-12);
    CHECK_NEAR(target.y, 0.0, 1e-12);
    CHECK_NEAR(target.z, -5.0, 1e-12);
}

TEST(look_at_keeps_world_up_pointing_up_on_screen) {
    const Mat4 view = Mat4::look_at({3, -4, 2}, {0, 0, 0}, {0, 0, 1});
    const Vec3 up = view.transform_direction({0, 0, 1});
    CHECK(up.y > 0.0);
    const Vec3 right = view.transform_direction(
        ultrasimple::geom::cross({-3, 4, -2}, {0, 0, 1}));
    CHECK(right.x > 0.0);
}

TEST(perspective_maps_the_near_and_far_planes_to_minus_one_and_one) {
    const Mat4 projection = Mat4::perspective(45.0, 1.0, 1.0, 10.0);
    const auto depth = [&projection](double distance) {
        const double z = projection.at(2, 2) * -distance + projection.at(2, 3);
        const double w = projection.at(3, 2) * -distance + projection.at(3, 3);
        return z / w;
    };
    CHECK_NEAR(depth(1.0), -1.0, 1e-12);
    CHECK_NEAR(depth(10.0), 1.0, 1e-12);
}

TEST(perspective_scales_x_by_the_aspect_ratio) {
    const Mat4 narrow = Mat4::perspective(60.0, 0.5, 0.1, 100.0);
    const Mat4 wide = Mat4::perspective(60.0, 2.0, 0.1, 100.0);
    CHECK_NEAR(narrow.at(0, 0) / narrow.at(1, 1), 2.0, 1e-12);
    CHECK_NEAR(wide.at(0, 0) / wide.at(1, 1), 0.5, 1e-12);
}

TEST(a_box_of_any_size_fits_the_default_view) {
    for (const double aspect : {0.5, 1.0, 1.6, 3.0}) {
        check_box_is_visible(0.001, 0.0, aspect);
        check_box_is_visible(1.0, 0.0, aspect);
        check_box_is_visible(1.0, -50.0, aspect);
        check_box_is_visible(10000.0, 5000.0, aspect);
    }
}

TEST(the_default_view_looks_from_above_the_xy_plane) {
    Bounds bounds;
    bounds.include({0, 0, 0});
    bounds.include({2, 2, 2});
    const View view = default_view(bounds, 1.0);
    // The camera is where the view matrix maps back to the origin of camera space.
    const Vec3 centre = view.view.transform_point(bounds.center());
    CHECK(centre.z < 0.0);  // in front of the camera
    const Vec3 up = view.view.transform_direction({0, 0, 1});
    CHECK(up.y > 0.0);  // Z is up on screen
}

TEST(no_bounds_still_gives_a_usable_view) {
    const View view = default_view(Bounds{}, 1.0);
    double w = 0.0;
    const Vec3 ndc = project(view, {0, 0, 0}, w);
    CHECK(w > 0.0);
    CHECK(std::abs(ndc.x) <= 1.0 && std::abs(ndc.y) <= 1.0);
}

TEST(a_bad_aspect_ratio_is_treated_as_one) {
    Bounds bounds;
    bounds.include({0, 0, 0});
    bounds.include({1, 1, 1});
    const View zero = default_view(bounds, 0.0);
    const View one = default_view(bounds, 1.0);
    CHECK_NEAR(zero.projection.at(0, 0), one.projection.at(0, 0), 1e-12);
}

TEST(bounds_grow_to_include_points) {
    Bounds bounds;
    CHECK(!bounds.valid);
    bounds.include({1, 2, 3});
    bounds.include({-1, 5, 0});
    CHECK(bounds.valid);
    CHECK_NEAR(bounds.min.x, -1.0, 1e-12);
    CHECK_NEAR(bounds.max.y, 5.0, 1e-12);
    CHECK_NEAR(bounds.center().z, 1.5, 1e-12);
    CHECK_NEAR(bounds.radius(), std::sqrt(4 + 9 + 9) * 0.5, 1e-12);
}
