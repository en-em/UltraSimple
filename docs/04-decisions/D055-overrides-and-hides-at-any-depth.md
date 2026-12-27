# D55 — Overrides and hides at any depth

Status: Accepted; built (storage PR 71, evaluation PR 76, commands PR 80)

## Decision

**Overrides and hides at any depth, and on dimensions.** Anything that a reference can name (D52) can be overridden: a parameter or a shape dimension of a child, a grandchild or deeper, for example `set! foo.bar.baz.box1.height = param1`; a shape at any depth can be hidden. The target is stored in the container's `submodels` entry as a path of identities: the ids of the instances to pass through, then a parameter id, or a shape id and a field name (§7.2). Examples: `@<bar>.@<baz>.@<param>`, `@<bar>.@<baz>.@<box1>.height`; a hide ends in a shape id. Only the field name stays text (D27). The expression is evaluated in the **container's** scope, so it may use the container's parameters and children; a child's own expressions still see only the child's names (D54). An override applies to that chain of instances only, so the same file included twice stays independent. **Precedence:** if several models override the same value, the one written in the outermost model wins; the inner override stays stored, unchanged, and is shadowed. **Purity** (D5) is judged on the expression in the file that defines the target, not on an override made by a model in between. **Stale** (D19, D53) also covers an instance or shape deleted on the way, a field that no longer exists and a dimension that is no longer a pure number; a file on the way that cannot be read makes the submodel unresolved (D51), and its entries are kept and reported. Names are what users type and see. Supersedes D17. Decided 22 Dec 2026; storage and stale detection built in PR 71, evaluation in PR 76, the commands in PR 80

## Rationale

Anything that can be named can be changed; outermost-wins removes the ambiguity that D17 avoided
