#include <cmath>

#include "geom/bounds.hpp"
#include "geom/guides.hpp"
#include "test_framework.hpp"

using ultrasimple::geom::Bounds;
using ultrasimple::geom::Guides;
using ultrasimple::geom::make_guides;
using ultrasimple::geom::nice_step;

TEST(nice_steps_are_one_two_or_five_times_a_power_of_ten) {
    CHECK_NEAR(nice_step(1.0), 1.0, 1e-12);
    CHECK_NEAR(nice_step(1.9), 1.0, 1e-12);
    CHECK_NEAR(nice_step(2.0), 2.0, 1e-12);
    CHECK_NEAR(nice_step(3.0), 2.0, 1e-12);
    CHECK_NEAR(nice_step(7.0), 5.0, 1e-12);
    CHECK_NEAR(nice_step(12.0), 10.0, 1e-12);
    CHECK_NEAR(nice_step(0.37), 0.2, 1e-12);
    CHECK_NEAR(nice_step(0.04), 0.02, 1e-12);
}

TEST(guides_for_no_bounds_are_a_small_default_grid) {
    const Guides guides = make_guides(Bounds{});
    CHECK(guides.step > 0.0);
    CHECK(guides.half_extent >= 1.0);
    CHECK(!guides.grid.empty());
    CHECK(guides.axes.size() == 6);
}

TEST(the_grid_lies_in_the_xy_plane_and_is_made_of_line_pairs) {
    Bounds bounds;
    bounds.include({0, 0, 0});
    bounds.include({2, 2, 2});
    const Guides guides = make_guides(bounds);
    CHECK(guides.grid.size() % 2 == 0);
    for (const auto& vertex : guides.grid) {
        CHECK_NEAR(vertex.z, 0.0, 1e-9);
    }
    const double lines = guides.half_extent / guides.step * 2.0 + 1.0;
    CHECK_NEAR(static_cast<double>(guides.grid.size()), 4.0 * std::round(lines), 1e-9);
}

TEST(the_axes_are_red_green_and_blue_from_the_origin) {
    const Guides guides = make_guides(Bounds{});
    CHECK(guides.axes.size() == 6);
    CHECK(guides.axes[0].r > guides.axes[0].g && guides.axes[0].r > guides.axes[0].b);
    CHECK(guides.axes[2].g > guides.axes[2].r && guides.axes[2].g > guides.axes[2].b);
    CHECK(guides.axes[4].b > guides.axes[4].r && guides.axes[4].b > guides.axes[4].g);
    for (std::size_t line = 0; line < 3; ++line) {
        const auto& from = guides.axes[line * 2];
        CHECK_NEAR(from.x, 0.0, 1e-12);
        CHECK_NEAR(from.y, 0.0, 1e-12);
        CHECK_NEAR(from.z, 0.0, 1e-12);
    }
    CHECK_NEAR(guides.axes[1].x, guides.half_extent, 1e-6);
    CHECK_NEAR(guides.axes[3].y, guides.half_extent, 1e-6);
    CHECK_NEAR(guides.axes[5].z, guides.half_extent, 1e-6);
}

TEST(the_grid_reaches_a_model_far_from_the_origin) {
    Bounds bounds;
    bounds.include({1000, -2000, 0});
    bounds.include({1001, -1999, 1});
    const Guides guides = make_guides(bounds);
    CHECK(guides.half_extent >= 2000.0);
}

TEST(the_number_of_grid_lines_stays_bounded) {
    Bounds bounds;
    bounds.include({-1e6, -1e6, 0});
    bounds.include({1e6, 1e6, 1});
    const Guides guides = make_guides(bounds);
    CHECK(guides.grid.size() <= 4 * 130);
    Bounds tiny;
    tiny.include({0, 0, 0});
    tiny.include({1e-4, 1e-4, 1e-4});
    CHECK(make_guides(tiny).grid.size() <= 4 * 130);
}

TEST(a_tiny_model_gets_a_fine_grid_and_a_large_one_a_coarse_grid) {
    Bounds tiny;
    tiny.include({0, 0, 0});
    tiny.include({0.01, 0.01, 0.01});
    Bounds large;
    large.include({0, 0, 0});
    large.include({100, 100, 100});
    CHECK(make_guides(tiny).step < 0.01);
    CHECK(make_guides(large).step > 5.0);
}
