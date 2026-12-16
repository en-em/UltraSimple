#include "geom/math.hpp"
#include "test_framework.hpp"

using ultrasimple::geom::local_matrix;
using ultrasimple::geom::Mat4;
using ultrasimple::geom::Vec3;

namespace {

constexpr double kTolerance = 1e-12;

void check_near(const Vec3& actual, double x, double y, double z) {
    CHECK_NEAR(actual.x, x, kTolerance);
    CHECK_NEAR(actual.y, y, kTolerance);
    CHECK_NEAR(actual.z, z, kTolerance);
}

}  // namespace

TEST(identity_leaves_points_and_directions_alone) {
    const Mat4 identity = Mat4::identity();
    check_near(identity.transform_point({1, 2, 3}), 1, 2, 3);
    check_near(identity.transform_direction({4, 5, 6}), 4, 5, 6);
    CHECK(local_matrix({0, 0, 0}, {0, 0, 0}).at(0, 0) == 1.0);
}

TEST(a_translation_moves_points_but_not_directions) {
    const Mat4 move = Mat4::translation({1, 2, 3});
    check_near(move.transform_point({1, 1, 1}), 2, 3, 4);
    check_near(move.transform_direction({1, 1, 1}), 1, 1, 1);
}

TEST(ninety_degrees_about_z_takes_x_to_y) {
    check_near(Mat4::rotation_z(90).transform_direction({1, 0, 0}), 0, 1, 0);
}

TEST(ninety_degrees_about_x_takes_y_to_z) {
    check_near(Mat4::rotation_x(90).transform_direction({0, 1, 0}), 0, 0, 1);
}

TEST(ninety_degrees_about_y_takes_z_to_x) {
    check_near(Mat4::rotation_y(90).transform_direction({0, 0, 1}), 1, 0, 0);
}

TEST(rotations_are_right_handed) {
    check_near(Mat4::rotation_z(90).transform_direction({0, 1, 0}), -1, 0, 0);
    check_near(Mat4::rotation_x(90).transform_direction({0, 0, 1}), 0, -1, 0);
    check_near(Mat4::rotation_y(90).transform_direction({1, 0, 0}), 0, 0, -1);
}

TEST(a_product_applies_the_right_hand_matrix_first) {
    const Mat4 product = Mat4::translation({10, 0, 0}) * Mat4::rotation_z(90);
    check_near(product.transform_point({1, 0, 0}), 10, 1, 0);
}

TEST(local_matrix_rotates_about_x_then_y_then_z) {
    // Rotating (0,1,0) about X by 90 gives (0,0,1); then about Y by 90 gives
    // (1,0,0). The opposite order would end at (0,0,1).
    const Mat4 matrix = local_matrix({0, 0, 0}, {90, 90, 0});
    check_near(matrix.transform_direction({0, 1, 0}), 1, 0, 0);
}

TEST(local_matrix_places_the_rotated_frame_at_the_shift) {
    const Mat4 matrix = local_matrix({1, 2, 3}, {0, 0, 90});
    check_near(matrix.transform_point({1, 0, 0}), 1, 3, 3);
    check_near(matrix.transform_point({0, 0, 0}), 1, 2, 3);
}

TEST(a_chain_of_two_systems_composes_parent_first) {
    const Mat4 parent = local_matrix({10, 0, 0}, {0, 0, 90});
    const Mat4 child = local_matrix({1, 0, 0}, {0, 0, 0});
    // The child origin is at (1,0,0) in the parent, which is rotated: x -> y.
    check_near((parent * child).transform_point({0, 0, 0}), 10, 1, 0);
}

TEST(float_conversion_is_column_major) {
    const auto values = Mat4::translation({1, 2, 3}).to_float();
    CHECK(values[0] == 1.0f);
    CHECK(values[12] == 1.0f);
    CHECK(values[13] == 2.0f);
    CHECK(values[14] == 3.0f);
    CHECK(values[15] == 1.0f);
}
