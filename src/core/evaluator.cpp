#include "core/evaluator.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "core/dependency_graph.hpp"
#include "core/reference.hpp"
#include "core/shape.hpp"
#include "expr/ast.hpp"
#include "expr/evaluator.hpp"
#include "expr/parser.hpp"

namespace ultrasimple::core {
namespace {

// Graph node keys are built from UUIDs, never from names.
std::string parameter_key(const Uuid& id) { return "p:" + id.str(); }

std::string dimension_key(const Uuid& shape, std::size_t index) {
    return "d:" + shape.str() + ":" + std::to_string(index);
}

std::string position_key(const Uuid& shape, std::size_t index) {
    return "s:" + shape.str() + ":" + std::to_string(index);
}

std::string shift_key(const Uuid& system, std::size_t index) {
    return "t:" + system.str() + ":" + std::to_string(index);
}

std::string rotate_key(const Uuid& system, std::size_t index) {
    return "r:" + system.str() + ":" + std::to_string(index);
}

std::string axis_name(std::size_t index) {
    static constexpr const char* kAxes[] = {"x", "y", "z"};
    return index < 3 ? std::string(kAxes[index]) : std::to_string(index);
}

struct Node {
    std::string key;
    std::string label;  // human-readable, used only in messages
    expr::ExprPtr ast;
    std::unordered_map<std::string, std::string> references;  // variable text -> node key
};

struct FieldName {
    const char* name;
    std::size_t index;
};

// Field names usable after "shape." in an expression. The layout of the
// remaining primitives is not specified yet.
std::optional<std::size_t> field_index(PrimitiveType type, std::string_view field) {
    static constexpr FieldName kBox[] = {{"width", 0}, {"height", 1}, {"depth", 2}};
    static constexpr FieldName kPyramid[] = {{"width", 0}, {"depth", 1}, {"height", 2}};
    static constexpr FieldName kCone[] = {{"radius", 0}, {"height", 1}};
    static constexpr FieldName kTruncatedCone[] = {
        {"bottom_radius", 0}, {"top_radius", 1}, {"height", 2}};
    static constexpr FieldName kSphere[] = {{"radius", 0}};

    const auto search = [&field](const auto& table) -> std::optional<std::size_t> {
        for (const auto& entry : table) {
            if (field == entry.name) {
                return entry.index;
            }
        }
        return std::nullopt;
    };

    switch (type) {
        case PrimitiveType::Box: return search(kBox);
        case PrimitiveType::Pyramid: return search(kPyramid);
        case PrimitiveType::Cone: return search(kCone);
        case PrimitiveType::TruncatedCone: return search(kTruncatedCone);
        case PrimitiveType::Sphere: return search(kSphere);
        case PrimitiveType::TruncatedPyramid: return std::nullopt;
    }
    return std::nullopt;
}

EvaluationProblem unknown(std::string message) {
    return {expr::ErrorKind::UnknownIdentifier, std::move(message)};
}

// Finds the entities the head of a reference may refer to. An identity head
// must name exactly one live entity; a name head is user-facing text and may
// match zero, one or several.
std::optional<EvaluationProblem> find_candidates(const Document& document,
                                                 const Reference::Segment& head,
                                                 std::vector<Uuid>& candidates) {
    if (!head.is_identity()) {
        candidates = document.candidates_for(head.name);
        if (candidates.empty()) {
            return unknown("unknown name '" + head.name + "'");
        }
        return std::nullopt;
    }

    if (document.entity(head.id) != nullptr) {
        candidates.push_back(head.id);
        return std::nullopt;
    }
    if (const Tombstone* stone = document.tombstone(head.id)) {
        return unknown("'" + head.to_string() + "' refers to deleted entity '" + stone->name + "'");
    }
    return unknown("no entity with identity '" + head.to_string() + "'");
}

// Translates the name used in an expression into the key of the node it
// refers to. Returns a problem if the name cannot be resolved to exactly one
// scalar.
std::optional<EvaluationProblem> resolve_reference(const Document& document,
                                                   const std::string& variable,
                                                   std::string& key_out) {
    const ReferenceParse parsed = Reference::parse(variable);
    if (!parsed.reference.has_value()) {
        return EvaluationProblem{expr::ErrorKind::Parse, parsed.error};
    }
    const Reference& reference = *parsed.reference;

    const std::string head = reference.head().to_string();
    std::vector<Uuid> candidates;
    if (const auto problem = find_candidates(document, reference.head(), candidates)) {
        return problem;
    }
    if (candidates.size() > 1) {
        return unknown("ambiguous name '" + head + "' matches " +
                       std::to_string(candidates.size()) +
                       " entities; rename one of them");
    }
    const Uuid& target = candidates.front();

    if (!reference.is_nested()) {
        if (document.parameter(target) == nullptr) {
            return unknown("'" + head + "' is not a scalar parameter");
        }
        key_out = parameter_key(target);
        return std::nullopt;
    }

    const Shape* shape = document.shape(target);
    if (shape == nullptr) {
        return unknown("'" + head + "' has no fields");
    }

    const Reference rest = reference.tail();
    if (rest.is_nested()) {
        return unknown("nested reference '" + variable + "' is not supported");
    }

    const std::string field = rest.head().to_string();
    const auto index = field_index(shape->type(), field);
    if (!index.has_value() || *index >= shape->dimensions().size()) {
        return unknown("'" + head + "' has no field '" + field + "'");
    }
    key_out = dimension_key(target, *index);
    return std::nullopt;
}

std::string with_labels(std::string text, const std::vector<Node>& nodes) {
    std::vector<const Node*> ordered;
    for (const auto& node : nodes) {
        ordered.push_back(&node);
    }
    std::sort(ordered.begin(), ordered.end(),
              [](const Node* a, const Node* b) { return a->key.size() > b->key.size(); });
    for (const Node* node : ordered) {
        std::size_t position = 0;
        while ((position = text.find(node->key, position)) != std::string::npos) {
            text.replace(position, node->key.size(), node->label);
            position += node->label.size();
        }
    }
    return text;
}

}  // namespace

ModelEvaluator::ModelEvaluator(Document& document) : document_(document) {}

EvaluationReport ModelEvaluator::evaluate() {
    EvaluationReport report;
    std::vector<Node> nodes;

    const auto add_node = [&](std::string key, std::string label, const std::string& source) {
        Node node{std::move(key), std::move(label), nullptr, {}};
        try {
            node.ast = expr::parse(source);
        } catch (const expr::Error& error) {
            report.problems.push_back({error.kind(), node.label + ": " + error.what()});
            return;
        }
        nodes.push_back(std::move(node));
    };

    for (const Uuid& id : document_.parameter_ids()) {
        const Parameter* parameter = document_.parameter(id);
        add_node(parameter_key(id), "parameter '" + parameter->name() + "'", parameter->source());
    }
    for (const Uuid& id : document_.shape_ids()) {
        const Shape* shape = document_.shape(id);
        for (std::size_t i = 0; i < shape->dimensions().size(); ++i) {
            add_node(dimension_key(id, i),
                     "shape '" + shape->name() + "' dimension " + std::to_string(i),
                     shape->dimensions()[i]);
        }
        for (std::size_t i = 0; i < shape->position().size(); ++i) {
            add_node(position_key(id, i),
                     "shape '" + shape->name() + "' position " + axis_name(i),
                     shape->position()[i]);
        }
    }
    for (const Uuid& id : document_.coordinate_system_ids()) {
        const CoordinateSystem* system = document_.coordinate_system(id);
        for (std::size_t i = 0; i < system->shift().size(); ++i) {
            add_node(shift_key(id, i),
                     "coordinate system '" + system->name() + "' shift " + axis_name(i),
                     system->shift()[i]);
        }
        for (std::size_t i = 0; i < system->rotate().size(); ++i) {
            add_node(rotate_key(id, i),
                     "coordinate system '" + system->name() + "' rotate " + axis_name(i),
                     system->rotate()[i]);
        }
    }
    if (!report.ok()) {
        return report;
    }

    for (Node& node : nodes) {
        std::vector<std::string> variables;
        expr::collect_variables(*node.ast, variables);
        for (const std::string& variable : variables) {
            std::string key;
            if (const auto problem = resolve_reference(document_, variable, key)) {
                report.problems.push_back({problem->kind, node.label + ": " + problem->message});
                continue;
            }
            node.references[variable] = std::move(key);
        }
    }
    if (!report.ok()) {
        return report;
    }

    DependencyGraph graph;
    for (const Node& node : nodes) {
        graph.add_node(node.key);
        for (const auto& [variable, key] : node.references) {
            graph.add_dependency(node.key, key);
        }
    }

    std::vector<std::string> order;
    try {
        order = graph.topological_order();
    } catch (const expr::Error& error) {
        report.problems.push_back({error.kind(), with_labels(error.what(), nodes)});
        return report;
    }

    std::unordered_map<std::string, const Node*> by_key;
    for (const Node& node : nodes) {
        by_key.emplace(node.key, &node);
    }

    std::unordered_map<std::string, double> computed;
    for (const std::string& key : order) {
        const Node& node = *by_key.at(key);
        try {
            const double value = expr::evaluate(
                *node.ast, [&](std::string_view variable) -> double {
                    return computed.at(node.references.at(std::string(variable)));
                });
            computed.emplace(key, value);
        } catch (const expr::Error& error) {
            report.problems.push_back({error.kind(), node.label + ": " + error.what()});
            return report;
        }
    }

    values_ = std::move(computed);
    for (const Uuid& id : document_.parameter_ids()) {
        document_.parameter(id)->set_cached_value(values_.at(parameter_key(id)));
    }
    return report;
}

std::optional<double> ModelEvaluator::parameter_value(const Uuid& id) const {
    const auto it = values_.find(parameter_key(id));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::dimension_value(const Uuid& shape,
                                                      std::size_t index) const {
    const auto it = values_.find(dimension_key(shape, index));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::shift_value(const Uuid& coordinate_system,
                                                  std::size_t axis) const {
    const auto it = values_.find(shift_key(coordinate_system, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::rotate_value(const Uuid& coordinate_system,
                                                   std::size_t axis) const {
    const auto it = values_.find(rotate_key(coordinate_system, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::position_value(const Uuid& shape, std::size_t axis) const {
    const auto it = values_.find(position_key(shape, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

}  // namespace ultrasimple::core
