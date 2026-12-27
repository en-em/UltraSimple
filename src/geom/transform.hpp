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
//
// For a model that is a submodel instance, `root` is the evaluator of the model
// that contains it and `chain` the instances that lead to it; the numbers are
// then read from `root`, so overrides apply, and fall back to `evaluator` when
// `root` has none.
[[nodiscard]] MatrixResult world_matrix(const core::Document& document,
                                        const core::ModelEvaluator& evaluator,
                                        const core::Uuid& system,
                                        const core::ModelEvaluator* root = nullptr,
                                        const core::InstanceChain* chain = nullptr);

// The world matrix of a shape: its coordinate system's matrix followed by the
// translation by the shape's position. `root` and `chain` as above.
[[nodiscard]] MatrixResult shape_matrix(const core::Document& document,
                                        const core::ModelEvaluator& evaluator,
                                        const core::Uuid& shape,
                                        const core::ModelEvaluator* root = nullptr,
                                        const core::InstanceChain* chain = nullptr);

}  // namespace ultrasimple::geom
