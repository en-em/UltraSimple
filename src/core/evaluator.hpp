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

// Evaluates all parameters and shape dimensions of ONE model in dependency
// order. The dependency graph is built per call and belongs to this model only.
// A model that contains submodels will evaluate each child with its own
// ModelEvaluator first, so no graph ever spans a model boundary and cycles
// across models cannot arise.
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

private:
    Document& document_;
    std::unordered_map<std::string, double> values_;
};

}  // namespace ultrasimple::core
