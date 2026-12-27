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

// A chain of submodel instances, outermost first, that leads from the model
// being evaluated to an instance somewhere below it: {a} is the instance a of
// the model, {a, b} is the instance b inside a. The empty chain is the model
// itself.
using InstanceChain = std::vector<Uuid>;

// Evaluates all parameters, shape dimensions and positions, and coordinate
// system shifts and rotations of ONE model in dependency order, as one graph.
//
// With a ChildSource the graph is expanded over every submodel instance that
// can be loaded, to any depth (D54): each instance contributes copies of the
// child's nodes, keyed by the chain of instance ids, so the same file included
// twice gives independent copies. The overrides stored in a model replace the
// expressions of their targets in the copies below it (D53, D55). An override
// expression is read in the scope of the model that holds it; when several
// models override the same value, the outermost one wins. An override that no
// longer fits (the target is gone, has no such field, or is no longer a plain
// number in the file that defines it) is not applied, and neither is one on or
// below an instance that cannot be loaded. Hides do not change evaluation.
// A cycle that runs through children or overrides is found and reported with
// the names along the way. Without a source, a reference into a submodel is an
// error.
//
// The accessors without a chain are for this model only; the ones with a chain
// give the value inside that instance, after the overrides.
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

    // The same inside the instance that `chain` leads to; `id` and `shape` are
    // ids in that instance's model. Empty if the chain was not expanded or the
    // model has not been evaluated successfully.
    [[nodiscard]] std::optional<double> parameter_value(const InstanceChain& chain,
                                                        const Uuid& id) const;
    [[nodiscard]] std::optional<double> dimension_value(const InstanceChain& chain,
                                                        const Uuid& shape,
                                                        std::size_t index) const;

    // Evaluated placement numbers; `axis` is 0, 1 or 2 for x, y and z. Empty
    // until the model has been evaluated successfully.
    [[nodiscard]] std::optional<double> shift_value(const Uuid& coordinate_system,
                                                    std::size_t axis) const;
    [[nodiscard]] std::optional<double> rotate_value(const Uuid& coordinate_system,
                                                     std::size_t axis) const;
    [[nodiscard]] std::optional<double> position_value(const Uuid& shape,
                                                       std::size_t axis) const;

    // The placement numbers inside the instance that `chain` leads to (defined
    // in evaluator_chain.cpp). The empty chain is this model.
    [[nodiscard]] std::optional<double> shift_value(const InstanceChain& chain,
                                                    const Uuid& coordinate_system,
                                                    std::size_t axis) const;
    [[nodiscard]] std::optional<double> rotate_value(const InstanceChain& chain,
                                                     const Uuid& coordinate_system,
                                                     std::size_t axis) const;
    [[nodiscard]] std::optional<double> position_value(const InstanceChain& chain,
                                                       const Uuid& shape,
                                                       std::size_t axis) const;

private:
    Document& document_;
    ChildSource* children_;
    std::unordered_map<std::string, double> values_;
};

}  // namespace ultrasimple::core
