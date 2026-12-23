#include "core/evaluator.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "core/dependency_graph.hpp"
#include "core/dimension_fields.hpp"
#include "core/pure_expression.hpp"
#include "core/reference.hpp"
#include "core/shape.hpp"
#include "core/submodel.hpp"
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

// The prefix that the nodes of the instance at the end of `chain` carry; the
// same text as Scope::prefix below.
std::string chain_prefix(const InstanceChain& chain) {
    std::string prefix;
    for (const Uuid& id : chain) {
        prefix += "i:" + id.str() + "/";
    }
    return prefix;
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
    Scope* scope = nullptr;  // where the expression is read: its own model, or for an
                             // override the model that holds the override
};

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

// The node an override or hide target leads to.
struct TargetNode {
    Scope* scope = nullptr;  // the instance that holds the node
    std::string key;         // the node's key inside that instance
};

// Follows an override target from `start`, the scope of the instance the
// override is stored in, through the instances it passes through to a parameter
// or to a dimension of a shape. Nothing is returned when the target no longer
// fits: an instance on the way is gone or cannot be loaded, the parameter or
// shape is gone, the shape has no such field, or the value is no longer a plain
// number in the file that defines it (D5, D55). The same rules as the stale
// check that runs on the files when a model is loaded.
std::optional<TargetNode> locate_target(Scope& start, const Reference& target) {
    const bool field = is_field_path(target);
    if (!field && !is_entity_path(target)) {
        return std::nullopt;
    }
    const auto& segments = target.segments();
    const std::size_t instances = field ? segments.size() - 2 : segments.size() - 1;

    Scope* scope = &start;
    for (std::size_t i = 0; i < instances; ++i) {
        const auto next = scope->children.find(segments[i].id);
        if (next == scope->children.end()) {
            return std::nullopt;
        }
        scope = next->second;
    }

    const Uuid& id = segments[instances].id;
    const Document& document = *scope->document;
    if (!field) {
        const Parameter* parameter = document.parameter(id);
        if (parameter == nullptr || !is_pure_expression(parameter->source())) {
            return std::nullopt;
        }
        return TargetNode{scope, parameter_key(id)};
    }

    const Shape* shape = document.shape(id);
    if (shape == nullptr) {
        return std::nullopt;
    }
    const auto index = dimension_field_index(shape->type(), target.last().name);
    if (!index.has_value() || *index >= shape->dimensions().size() ||
        !is_pure_expression(shape->dimensions()[*index])) {
        return std::nullopt;
    }
    return TargetNode{scope, dimension_key(id, *index)};
}

// Builds the nodes of the model and of every submodel instance below it, applies
// the overrides, and finds what each expression refers to.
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
        expand_instances(*root_);
        if (!report_.ok()) {
            return;
        }
        apply_overrides();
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

    // Loads every submodel instance of `scope` that can be loaded, and theirs in
    // turn. An instance that cannot be loaded is left out; it is reported only
    // if an expression reads from it.
    void expand_instances(Scope& scope) {
        for (const Uuid& id : scope.document->submodel_ids()) {
            const Submodel* instance = scope.document->submodel(id);
            if (instance == nullptr) {
                continue;
            }
            std::string reason;
            (void)child_of(scope, id, *instance, reason);
        }
    }

    // Replaces the expression of every override target by the override. The
    // scopes are in the order they were created, so a model comes before the
    // models below it, and the first override of a node is the outermost one,
    // which wins (D55).
    void apply_overrides() {
        std::unordered_map<std::string, std::size_t> index_of;
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            index_of.emplace(nodes_[i].key, i);
        }
        std::unordered_set<std::string> taken;

        for (const auto& holder : scopes_) {
            Scope& container = *holder;
            for (const Uuid& id : container.document->submodel_ids()) {
                const Submodel* instance = container.document->submodel(id);
                const auto child = container.children.find(id);
                if (instance == nullptr || child == container.children.end()) {
                    continue;  // not loaded: its overrides are kept but do nothing
                }
                for (const SubmodelOverride& change : instance->overrides()) {
                    const std::optional<TargetNode> target =
                        locate_target(*child->second, change.target);
                    if (!target.has_value()) {
                        continue;
                    }
                    const std::string key = target->scope->prefix + target->key;
                    if (!taken.insert(key).second) {
                        continue;  // an outer model overrides this value already
                    }
                    const auto found = index_of.find(key);
                    if (found == index_of.end()) {
                        continue;
                    }
                    Node& node = nodes_[found->second];
                    try {
                        node.ast = expr::parse(change.expression);
                    } catch (const expr::Error& error) {
                        report_.problems.push_back(
                            {error.kind(), node.label + " (override): " + error.what()});
                        continue;
                    }
                    node.scope = &container;
                    node.label += " (override)";
                }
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
        expand_instances(*raw);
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
            const auto index = dimension_field_index(shape->type(), field);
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

std::optional<double> ModelEvaluator::parameter_value(const InstanceChain& chain,
                                                      const Uuid& id) const {
    const auto it = values_.find(chain_prefix(chain) + parameter_key(id));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::dimension_value(const InstanceChain& chain,
                                                      const Uuid& shape,
                                                      std::size_t index) const {
    const auto it = values_.find(chain_prefix(chain) + dimension_key(shape, index));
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
