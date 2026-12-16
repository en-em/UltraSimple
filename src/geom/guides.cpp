#include "geom/guides.hpp"

#include <algorithm>
#include <cmath>

namespace ultrasimple::geom {
namespace {

constexpr int kMaxHalfLines = 50;

void add_line(std::vector<LineVertex>& lines, const Vec3& from, const Vec3& to, float r, float g,
              float b) {
    lines.push_back({static_cast<float>(from.x), static_cast<float>(from.y),
                     static_cast<float>(from.z), r, g, b});
    lines.push_back({static_cast<float>(to.x), static_cast<float>(to.y), static_cast<float>(to.z),
                     r, g, b});
}

}  // namespace

double nice_step(double approximate) {
    const double power = std::pow(10.0, std::floor(std::log10(approximate)));
    const double ratio = approximate / power;
    if (ratio < 2.0) {
        return power;
    }
    return ratio < 5.0 ? 2.0 * power : 5.0 * power;
}

Guides make_guides(const Bounds& bounds) {
    double radius = 1.0;
    double reach = 1.0;
    if (bounds.valid) {
        radius = bounds.radius() > 0.0 ? bounds.radius() : 1.0;
        reach = std::max({std::abs(bounds.min.x), std::abs(bounds.max.x), std::abs(bounds.min.y),
                          std::abs(bounds.max.y), radius});
    }

    Guides guides;
    guides.step = nice_step(radius / 5.0);
    int half_lines = static_cast<int>(std::ceil(reach / guides.step));
    if (half_lines > kMaxHalfLines) {
        guides.step = nice_step(reach / (kMaxHalfLines / 2));
        half_lines = static_cast<int>(std::ceil(reach / guides.step));
    }
    guides.half_extent = half_lines * guides.step;

    const double half = guides.half_extent;
    for (int i = -half_lines; i <= half_lines; ++i) {
        const double offset = i * guides.step;
        add_line(guides.grid, {offset, -half, 0.0}, {offset, half, 0.0}, 0.35f, 0.37f, 0.40f);
        add_line(guides.grid, {-half, offset, 0.0}, {half, offset, 0.0}, 0.35f, 0.37f, 0.40f);
    }

    add_line(guides.axes, {0.0, 0.0, 0.0}, {half, 0.0, 0.0}, 0.90f, 0.20f, 0.20f);
    add_line(guides.axes, {0.0, 0.0, 0.0}, {0.0, half, 0.0}, 0.20f, 0.80f, 0.20f);
    add_line(guides.axes, {0.0, 0.0, 0.0}, {0.0, 0.0, half}, 0.30f, 0.45f, 0.95f);
    return guides;
}

}  // namespace ultrasimple::geom
