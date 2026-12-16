#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "core/uuid.hpp"
#include "geom/math.hpp"
#include "geom/mesh.hpp"

namespace ultrasimple::geom {

// One drawable shape: its mesh in the shape's own frame, the matrix placing it
// in the world, and its appearance.
struct SceneShape {
    core::Uuid id;
    std::string name;
    core::PrimitiveType type = core::PrimitiveType::Box;
    Mesh mesh;
    Mat4 world;
    std::array<float, 3> color{0.8f, 0.8f, 0.8f};  // red, green, blue, 0 to 1
    double opacity = 1.0;                          // 0 to 1
};

struct Scene {
    std::vector<SceneShape> shapes;
};

struct SceneResult {
    Scene scene;
    std::vector<std::string> warnings;
};

// "#rrggbb" in any letter case; anything else gives nullopt.
[[nodiscard]] std::optional<std::array<float, 3>> parse_color(std::string_view text);

// Builds the scene of a model that has already been evaluated by `evaluator`;
// nothing is evaluated here. A shape that cannot be drawn (no mesh for its
// primitive yet, a negative dimension, missing evaluated values) is left out
// and named in a warning. Submodel instances are not included yet.
[[nodiscard]] SceneResult build_scene(const core::Document& document,
                                      const core::ModelEvaluator& evaluator);

}  // namespace ultrasimple::geom
