#pragma once

#include <vector>

#include "geom/bounds.hpp"

namespace ultrasimple::geom {

struct LineVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

// Lines to draw so the orientation of a model is obvious. Each pair of
// consecutive vertices is one line segment.
struct Guides {
    std::vector<LineVertex> grid;  // a grey grid in the XY plane (z = 0)
    std::vector<LineVertex> axes;  // X red, Y green and Z blue, from the origin
    double step = 1.0;             // distance between grid lines
    double half_extent = 1.0;      // the grid reaches from -half_extent to +half_extent
};

// A step of 1, 2 or 5 times a power of ten that is not larger than
// `approximate`, which must be positive.
[[nodiscard]] double nice_step(double approximate);

// A grid and axes sized to a model: about five grid steps across its radius,
// and wide enough to reach the model wherever it sits. No bounds gives a
// small default grid.
[[nodiscard]] Guides make_guides(const Bounds& bounds);

}  // namespace ultrasimple::geom
