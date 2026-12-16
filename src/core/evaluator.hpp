#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/document.hpp"
#include "core/uuid.hpp"
#include "expr/error.hpp"

namespace ultrasimple::core {

struct EvaluationProblem {
    expr::ErrorKind kind{expr::ErrorKind::Parse};
    std::string message;
};

struct EvaluationReport {
    std::vector<EvaluationProblem> problems;

    [[nodiscard]] bool ok() const noexcept { return problems.empty(); }
};

// Evaluates all parameters, shape dimensions and positions, and coordinate
// system shifts and rotations of ONE model in dependency order. The dependency
// graph is built per call and belongs to this model only. Submodel instances
// are not evaluated yet. D54 designs a single graph expanded over the
// instances, because an override lets a child's values depend on its container
// and so cycles can span models.
//
// Evaluation is all-or-nothing: if any problem is found, previously computed
// values and cached parameter values are left untouched.
class ModelEvaluator {
public:
    explicit ModelEvaluator(Document& document);

    EvaluationReport evaluate();

    [[nodiscard]] std::optional<double> parameter_value(const Uuid& id) const;
    [[nodiscard]] std::optional<double> dimension_value(const Uuid& shape,
                                                        std::size_t index) const;

    // Evaluated placement numbers; `axis` is 0, 1 or 2 for x, y and z. Empty
    // until the model has been evaluated successfully.
    [[nodiscard]] std::optional<double> shift_value(const Uuid& coordinate_system,
                                                    std::size_t axis) const;
    [[nodiscard]] std::optional<double> rotate_value(const Uuid& coordinate_system,
                                                     std::size_t axis) const;
    [[nodiscard]] std::optional<double> position_value(const Uuid& shape,
                                                       std::size_t axis) const;

private:
    Document& document_;
    std::unordered_map<std::string, double> values_;
};

}  // namespace ultrasimple::core
