#include <string>
#include <vector>

#include "core/dependency_graph.hpp"
#include "expr/error.hpp"
#include "test_framework.hpp"

using ultrasimple::core::DependencyGraph;
using ultrasimple::expr::ErrorKind;

TEST(topological_order_places_dependencies_first) {
    DependencyGraph graph;
    graph.add_dependency("b", "a");
    graph.add_dependency("c", "b");

    const auto order = graph.topological_order();
    CHECK(order.size() == 3);
    CHECK(order[0] == "a");
    CHECK(order[1] == "b");
    CHECK(order[2] == "c");
}

TEST(cycle_is_detected) {
    DependencyGraph graph;
    graph.add_dependency("a", "b");
    graph.add_dependency("b", "a");
    CHECK_THROWS_KIND(graph.topological_order(), ErrorKind::Cycle);
}

TEST(self_cycle_is_detected) {
    DependencyGraph graph;
    graph.add_dependency("a", "a");
    CHECK_THROWS_KIND(graph.topological_order(), ErrorKind::Cycle);
}

TEST(dependents_are_transitive) {
    DependencyGraph graph;
    graph.add_dependency("b", "a");
    graph.add_dependency("c", "b");

    const auto dependents = graph.dependents_of("a");
    CHECK(dependents.size() == 2);
}

TEST(independent_nodes_have_no_dependents) {
    DependencyGraph graph;
    graph.add_node("a");
    graph.add_node("b");
    CHECK(graph.dependents_of("a").empty());
}
