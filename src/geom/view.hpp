#pragma once

#include "geom/bounds.hpp"
#include "geom/math.hpp"

namespace ultrasimple::geom {

struct View {
    Mat4 view;
    Mat4 projection;
};

// A fixed camera that shows everything inside `bounds`, whatever its size: it
// looks at the centre from a corner above the XY plane (Z is up), far enough
// away that the bounding sphere fits the window whether it is wide or tall.
// With no bounds, a unit box at the origin is shown. `aspect` is width over
// height.
[[nodiscard]] View default_view(const Bounds& bounds, double aspect);

}  // namespace ultrasimple::geom
