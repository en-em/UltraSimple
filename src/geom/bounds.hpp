#pragma once

#include <algorithm>

#include "geom/math.hpp"

namespace ultrasimple::geom {

// An axis-aligned box around a set of points.
struct Bounds {
    Vec3 min;
    Vec3 max;
    bool valid = false;  // false until a point has been added

    void include(const Vec3& point) noexcept {
        if (!valid) {
            min = point;
            max = point;
            valid = true;
            return;
        }
        min = {std::min(min.x, point.x), std::min(min.y, point.y), std::min(min.z, point.z)};
        max = {std::max(max.x, point.x), std::max(max.y, point.y), std::max(max.z, point.z)};
    }

    [[nodiscard]] Vec3 center() const noexcept { return (min + max) * 0.5; }

    // Half the length of the diagonal: the radius of a sphere around the box.
    [[nodiscard]] double radius() const noexcept { return valid ? length(max - min) * 0.5 : 0.0; }
};

}  // namespace ultrasimple::geom
