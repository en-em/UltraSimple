#pragma once

#include "geom/bounds.hpp"
#include "geom/scene.hpp"

namespace ultrasimple::geom {

// The box around every vertex of every shape of the scene, in world
// coordinates. Not valid for an empty scene.
[[nodiscard]] Bounds scene_bounds(const Scene& scene);

}  // namespace ultrasimple::geom
