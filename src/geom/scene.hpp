#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/child_source.hpp"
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
    core::Uuid id;  // the id of the shape in the model that defines it
    std::string name;
    // The names that lead to the shape, joined with '/': the submodel instances
    // it sits in, then its own name, for example "leg2/foot". For a shape of
    // the top-level model this is just its name.
    std::string path;
    core::PrimitiveType type = core::PrimitiveType::Box;
    Mesh mesh;
    Mat4 world;
    std::array<float, 3> color{0.8f, 0.8f, 0.8f};  // red, green, blue, 0 to 1
    double opacity = 1.0;                          // 0 to 1
};

struct Scene {
    std::vector<SceneShape> shapes;
    // How many shapes the models that were read contain, drawn or not, the
    // shapes of submodels included. A submodel that cannot be read adds nothing
    // here, and neither does a shape that a container hides. At least
    // `shapes.size()`.
    std::size_t shape_total = 0;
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
// and named in a warning. Submodel instances are not included.
[[nodiscard]] SceneResult build_scene(const core::Document& document,
                                      const core::ModelEvaluator& evaluator);

// The same, and the shapes of the submodel instances are added too.
// `container_file` is the file the model was loaded from; relative submodel
// paths are resolved against its folder (D50). Nested submodels are followed. A
// child that cannot be read, is not a valid model, does not evaluate, or would
// include a file that is already being included contributes nothing and is
// named in a warning (D51).
//
// `children` is the source of the model's submodel files that `evaluator` used
// (see ModelEvaluator). When it is given, a child is taken from it, so a model
// that is open in the session is seen with its unsaved edits, and the numbers
// of a shape inside an instance are read from `evaluator` by the chain of
// instances, so the overrides of the containers apply (D53, D55). Shapes that a
// container hides are left out. Without `children`, each child is read from its
// file and shown as that file defines it.
[[nodiscard]] SceneResult build_scene(const core::Document& document,
                                      const core::ModelEvaluator& evaluator,
                                      const std::filesystem::path& container_file,
                                      core::ChildSource* children = nullptr);

}  // namespace ultrasimple::geom
