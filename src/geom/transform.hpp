#pragma once

#include <optional>
#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/uuid.hpp"
#include "geom/math.hpp"

namespace ultrasimple::geom {

// A matrix, or the reason there is none.
struct MatrixResult {
    std::optional<Mat4> matrix;
    std::string error;
};

// The matrix taking a point of a coordinate system into the model's world: the
// local matrices of the parent chain multiplied from the root. The model must
// have been evaluated. Fails for an unknown system, a missing parent, a parent
// cycle (only possible in a hand-edited file) or missing evaluated values.
[[nodiscard]] MatrixResult world_matrix(const core::Document& document,
                                        const core::ModelEvaluator& evaluator,
                                        const core::Uuid& system);

// The world matrix of a shape: its coordinate system's matrix followed by the
// translation by the shape's position.
[[nodiscard]] MatrixResult shape_matrix(const core::Document& document,
                                        const core::ModelEvaluator& evaluator,
                                        const core::Uuid& shape);

}  // namespace ultrasimple::geom
