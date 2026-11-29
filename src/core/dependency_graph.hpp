#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ultrasimple::core {

class DependencyGraph {
public:
    void add_node(std::string name);

    void add_dependency(std::string_view node, std::string_view depends_on);

    [[nodiscard]] bool contains(std::string_view name) const;

    [[nodiscard]] const std::unordered_set<std::string>& dependencies_of(
        std::string_view name) const;

    [[nodiscard]] std::vector<std::string> topological_order() const;

    [[nodiscard]] std::vector<std::string> dependents_of(std::string_view name) const;

private:
    std::unordered_map<std::string, std::unordered_set<std::string>> edges_;
};

}  // namespace ultrasimple::core
