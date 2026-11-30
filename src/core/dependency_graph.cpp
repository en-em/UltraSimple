#include "core/dependency_graph.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "expr/error.hpp"

namespace ultrasimple::core {
namespace {

const std::unordered_set<std::string> kEmpty;

}  // namespace

void DependencyGraph::add_node(std::string name) { edges_.try_emplace(std::move(name)); }

void DependencyGraph::add_dependency(std::string_view node, std::string_view depends_on) {
    edges_[std::string(node)].insert(std::string(depends_on));
    edges_.try_emplace(std::string(depends_on));
}

bool DependencyGraph::contains(std::string_view name) const {
    return edges_.find(std::string(name)) != edges_.end();
}

const std::unordered_set<std::string>& DependencyGraph::dependencies_of(
    std::string_view name) const {
    const auto it = edges_.find(std::string(name));
    return it == edges_.end() ? kEmpty : it->second;
}

std::vector<std::string> DependencyGraph::topological_order() const {
    enum class Mark { Unvisited, Visiting, Done };

    std::unordered_map<std::string, Mark> marks;
    std::vector<std::string> order;
    std::vector<std::string> stack;

    std::function<void(const std::string&)> visit = [&](const std::string& node) {
        Mark& mark = marks[node];
        if (mark == Mark::Done) return;
        if (mark == Mark::Visiting) {
            std::string cycle;
            const auto start = std::find(stack.begin(), stack.end(), node);
            for (auto it = start; it != stack.end(); ++it) {
                cycle += *it;
                cycle += " -> ";
            }
            cycle += node;
            throw expr::Error(expr::ErrorKind::Cycle, "dependency cycle: " + cycle);
        }

        mark = Mark::Visiting;
        stack.push_back(node);

        const auto it = edges_.find(node);
        if (it != edges_.end()) {
            for (const auto& dependency : it->second) {
                visit(dependency);
            }
        }

        stack.pop_back();
        mark = Mark::Done;
        order.push_back(node);
    };

    for (const auto& [node, _] : edges_) {
        visit(node);
    }
    return order;
}

std::vector<std::string> DependencyGraph::dependents_of(std::string_view name) const {
    std::unordered_set<std::string> visited;
    std::vector<std::string> queue{std::string(name)};
    std::vector<std::string> result;

    while (!queue.empty()) {
        const std::string current = queue.back();
        queue.pop_back();

        for (const auto& [node, dependencies] : edges_) {
            if (dependencies.count(current) != 0 && visited.insert(node).second) {
                result.push_back(node);
                queue.push_back(node);
            }
        }
    }
    return result;
}

}  // namespace ultrasimple::core
