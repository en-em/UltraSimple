# D30 — One dependency graph per model

Status: Superseded by D54

## Decision

**Superseded by D54.** It said: one dependency graph per model; a submodel may refer to its children, never to its parent; overrides are pure numbers; so no cross-model cycles can arise. That fails once an override is an expression: an override replaces a child parameter with an expression written in the container, so a child's value can depend on its container's values. What stays true: a child's own expressions refer only to names inside the child

## Rationale

Redone on 14 Dec 2026 after the counter-example in D54
