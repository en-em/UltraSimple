#pragma once

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/child_source.hpp"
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
// system shifts and rotations of ONE model in dependency order, as one graph.
//
// With a ChildSource the graph is expanded over the submodel instances that the
// model's expressions read from (D52, D54): each such instance contributes
// copies of the child's nodes, keyed by the chain of instance ids, so the same
// file included twice gives independent copies, and a cycle that runs through
// a child is found and reported with the names along the way. Without a
// source, a reference into a submodel is an error. The values of the children
// are used but not exposed; the accessors below are for this model only.
//
// Evaluation is all-or-nothing: if any problem is found, previously computed
// values and cached parameter values are left untouched.
class ModelEvaluator {
public:
    explicit ModelEvaluator(Document& document, ChildSource* children = nullptr);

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
    ChildSource* children_;
    std::unordered_map<std::string, double> values_;
};

}  // namespace ultrasimple::core
