#include "core/evaluator.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/dependency_graph.hpp"
#include "core/reference.hpp"
#include "core/shape.hpp"
#include "expr/ast.hpp"
#include "expr/evaluator.hpp"
#include "expr/parser.hpp"

namespace ultrasimple::core {
namespace {

// The deepest chain of submodels that is expanded.
constexpr std::size_t kMaxSubmodelDepth = 32;

// Graph node keys are built from UUIDs, never from names. Nodes of a submodel
// instance get the prefix of the instance chain in front of these.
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

// One model whose nodes are in the graph: the model being evaluated, or a
// submodel instance reached from it.
struct Scope {
    const Document* document = nullptr;
    ChildSource* source = nullptr;
    std::shared_ptr<const Document> held_document;  // keeps a loaded child alive
    std::shared_ptr<ChildSource> held_source;
    std::string prefix;  // "" for the model itself, "i:<instance>/..." for a child
    std::string path;    // "" for the model itself, "leg" or "leg.foot" for a child
    std::string file;    // the child's file name, for messages
    std::size_t depth = 0;
    std::unordered_map<Uuid, Scope*, UuidHash> children;
    std::unordered_map<Uuid, std::string, UuidHash> failures;
};

struct Node {
    std::string key;
    std::string label;  // human-readable, used only in messages
    expr::ExprPtr ast;
    std::unordered_map<std::string, std::string> references;  // variable text -> node key
    Scope* scope = nullptr;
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

// The name a user knows a segment by. Ids are never shown: an identity is
// shown as the entity's current name, or the name it had when it was deleted.
std::string name_of(const Document& document, const Reference::Segment& segment) {
    if (!segment.is_identity()) {
        return segment.name;
    }
    if (const NamedEntity* entity = document.entity(segment.id)) {
        return entity->name();
    }
    if (const Tombstone* stone = document.tombstone(segment.id)) {
        return stone->name;
    }
    return "?";
}

// The text of a path after the head, without ids.
std::string path_text(const Reference& reference) {
    std::string text;
    for (const Reference::Segment& segment : reference.segments()) {
        if (!text.empty()) {
            text.push_back('.');
        }
        text += segment.is_identity() ? std::string("?") : segment.name;
    }
    return text;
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
        return unknown("a reference refers to deleted entity '" + stone->name + "'");
    }
    return unknown("no entity with identity matches this reference");
}

// Builds the nodes of the model and of the submodel instances its expressions
// read from, and finds what each expression refers to.
class Expansion {
public:
    Expansion(Document& root, ChildSource* source, EvaluationReport& report) : report_(report) {
        auto top = std::make_unique<Scope>();
        top->document = &root;
        top->source = source;
        root_ = top.get();
        scopes_.push_back(std::move(top));
    }

    std::vector<Node>& nodes() { return nodes_; }

    void build() {
        add_scope_nodes(*root_);
        if (!report_.ok()) {
            return;
        }
        // Resolving a reference may add the nodes of a child, so this is an
        // index loop over a vector that grows.
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            resolve_node(i);
        }
    }

private:
    void add_node(Scope& scope, std::string key, std::string label, const std::string& source) {
        if (!scope.path.empty()) {
            label += " in submodel '" + scope.path + "'";
        }
        Node node;
        node.key = scope.prefix + key;
        node.label = std::move(label);
        node.scope = &scope;
        try {
            node.ast = expr::parse(source);
        } catch (const expr::Error& error) {
            report_.problems.push_back({error.kind(), node.label + ": " + error.what()});
            return;
        }
        nodes_.push_back(std::move(node));
    }

    void add_scope_nodes(Scope& scope) {
        const Document& document = *scope.document;
        for (const Uuid& id : document.parameter_ids()) {
            const Parameter* parameter = document.parameter(id);
            add_node(scope, parameter_key(id), "parameter '" + parameter->name() + "'",
                     parameter->source());
        }
        for (const Uuid& id : document.shape_ids()) {
            const Shape* shape = document.shape(id);
            for (std::size_t i = 0; i < shape->dimensions().size(); ++i) {
                add_node(scope, dimension_key(id, i),
                         "shape '" + shape->name() + "' dimension " + std::to_string(i),
                         shape->dimensions()[i]);
            }
            for (std::size_t i = 0; i < shape->position().size(); ++i) {
                add_node(scope, position_key(id, i),
                         "shape '" + shape->name() + "' position " + axis_name(i),
                         shape->position()[i]);
            }
        }
        for (const Uuid& id : document.coordinate_system_ids()) {
            const CoordinateSystem* system = document.coordinate_system(id);
            for (std::size_t i = 0; i < system->shift().size(); ++i) {
                add_node(scope, shift_key(id, i),
                         "coordinate system '" + system->name() + "' shift " + axis_name(i),
                         system->shift()[i]);
            }
            for (std::size_t i = 0; i < system->rotate().size(); ++i) {
                add_node(scope, rotate_key(id, i),
                         "coordinate system '" + system->name() + "' rotate " + axis_name(i),
                         system->rotate()[i]);
            }
        }
    }

    void resolve_node(std::size_t index) {
        std::vector<std::string> variables;
        expr::collect_variables(*nodes_[index].ast, variables);
        // Copies: resolving may add nodes and so move the vector's contents.
        const std::string label = nodes_[index].label;
        Scope* scope = nodes_[index].scope;

        std::unordered_map<std::string, std::string> references;
        for (const std::string& variable : variables) {
            std::string key;
            if (const auto problem = resolve_reference(*scope, variable, key)) {
                report_.problems.push_back({problem->kind, label + ": " + problem->message});
                continue;
            }
            references[variable] = std::move(key);
        }
        nodes_[index].references = std::move(references);
    }

    // The expansion of the instance `id` of `scope`, loaded on first use. Null,
    // with the reason in `reason`, if the instance cannot be used.
    Scope* child_of(Scope& scope, const Uuid& id, const Submodel& instance, std::string& reason) {
        if (const auto found = scope.children.find(id); found != scope.children.end()) {
            return found->second;
        }
        if (const auto failed = scope.failures.find(id); failed != scope.failures.end()) {
            reason = failed->second;
            return nullptr;
        }
        const auto fail = [&](std::string why) -> Scope* {
            scope.failures.emplace(id, why);
            reason = std::move(why);
            return nullptr;
        };
        if (scope.source == nullptr) {
            return fail("the model's files are not available here");
        }
        if (scope.depth >= kMaxSubmodelDepth) {
            return fail("submodels are nested more than " + std::to_string(kMaxSubmodelDepth) +
                        " levels deep");
        }
        LoadedChild loaded = scope.source->load(instance);
        if (!loaded.ok()) {
            return fail(loaded.problem.empty() ? std::string("it cannot be loaded")
                                               : loaded.problem);
        }

        auto child = std::make_unique<Scope>();
        child->held_document = loaded.document;
        child->held_source = loaded.source;
        child->document = child->held_document.get();
        child->source = child->held_source.get();
        child->prefix = scope.prefix + "i:" + id.str() + "/";
        child->path = scope.path.empty() ? instance.name() : scope.path + "." + instance.name();
        child->file = loaded.file_label;
        child->depth = scope.depth + 1;
        Scope* raw = child.get();
        scopes_.push_back(std::move(child));
        scope.children.emplace(id, raw);
        add_scope_nodes(*raw);
        return raw;
    }

    std::optional<EvaluationProblem> resolve_reference(Scope& scope, const std::string& variable,
                                                       std::string& key_out) {
        const ReferenceParse parsed = Reference::parse(variable);
        if (!parsed.reference.has_value()) {
            return EvaluationProblem{expr::ErrorKind::Parse, parsed.error};
        }
        return resolve_in(scope, *parsed.reference, key_out);
    }

    // Translates a reference, read in `scope`, into the key of the node it
    // refers to, or a problem. A path continues into a child model when its
    // head names a submodel; each later segment is resolved in that child.
    std::optional<EvaluationProblem> resolve_in(Scope& scope, const Reference& reference,
                                                std::string& key_out) {
        const Document& document = *scope.document;

        std::vector<Uuid> candidates;
        if (const auto problem = find_candidates(document, reference.head(), candidates)) {
            return problem;
        }
        const std::string head = name_of(document, reference.head());
        if (candidates.size() > 1) {
            return unknown("ambiguous name '" + head + "' matches " +
                           std::to_string(candidates.size()) + " entities; rename one of them");
        }
        const Uuid& target = candidates.front();

        if (!reference.is_nested()) {
            if (document.parameter(target) == nullptr) {
                return unknown("'" + head + "' is not a scalar parameter");
            }
            key_out = scope.prefix + parameter_key(target);
            return std::nullopt;
        }

        const Reference rest = reference.tail();

        if (const Shape* shape = document.shape(target)) {
            if (rest.is_nested()) {
                return unknown("nested reference '" + head + "." + path_text(rest) +
                               "' is not supported");
            }
            const std::string field = path_text(rest);
            const auto index = field_index(shape->type(), field);
            if (!index.has_value() || *index >= shape->dimensions().size()) {
                return unknown("'" + head + "' has no field '" + field + "'");
            }
            key_out = scope.prefix + dimension_key(target, *index);
            return std::nullopt;
        }

        if (const Submodel* instance = document.submodel(target)) {
            std::string reason;
            Scope* child = child_of(scope, target, *instance, reason);
            if (child == nullptr) {
                return unknown("submodel '" + head + "' is unresolved (" + reason +
                               "), so it cannot be used in an expression");
            }
            if (auto problem = resolve_in(*child, rest, key_out)) {
                problem->message =
                    "in submodel '" + head + "' (" + child->file + "): " + problem->message;
                return problem;
            }
            return std::nullopt;
        }

        return unknown("'" + head + "' has no fields");
    }

    EvaluationReport& report_;
    Scope* root_ = nullptr;
    std::vector<std::unique_ptr<Scope>> scopes_;
    std::vector<Node> nodes_;
};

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

ModelEvaluator::ModelEvaluator(Document& document, ChildSource* children)
    : document_(document), children_(children) {}

EvaluationReport ModelEvaluator::evaluate() {
    EvaluationReport report;
    Expansion expansion(document_, children_, report);
    expansion.build();
    if (!report.ok()) {
        return report;
    }
    const std::vector<Node>& nodes = expansion.nodes();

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
