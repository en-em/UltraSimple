# D54 — Evaluation across models

Status: Accepted; built (PR 65 for reads, PR 76 for overrides)

## Decision

**Evaluation across models.** There is one dependency graph per top-level model, expanded over its submodel instances: each resolved instance contributes copies of the child's parameter and dimension nodes, keyed by the chain of instance UUIDs and expanded recursively, so the same file included twice gives independent copies. An expression is resolved in the scope where it was written: a child's expressions see only the child's names, an override expression sees the container's. An override replaces the expression of the target parameter or dimension in that instance's copy. The expansion also follows override paths, so a deep target is expanded even when no expression reads from it (D55). Because of overrides a child's value can depend on its container's values, so **cycles can span models**: if the child has `height = width`, the container may set `child.width = 42` and `height` becomes 42, but `child.width = child.height` is a cycle. The topological sort over the expanded graph finds such cycles and the error shows the path across instances, for example `p -> leg.width -> leg.height (override) -> p`. Evaluation stays all-or-nothing (D34). `ModelEvaluator` does no file access; the session hands it the loaded child documents. Supersedes the graph part of D30; D18 stands. Decided 14 Dec 2026. Built: PR 65 expands the graph over the instances that expressions read from. PR 76 expands every loadable instance to any depth and evaluates overrides on parameters and dimensions, the outermost winning; overrides on or below an unresolved instance are ignored (D51), and hides do not affect evaluation

## Rationale

The earlier "no cross-model cycles" argument assumed number-only overrides; with expression overrides the graph has to span instances
