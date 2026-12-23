## 6. Override conflicts — resolved

The rule "only pure-number values may be overridden" removes most conflicts. The
remaining cases are decided:

1. **Multi-level override — permitted (D55).** A model may override parameters and
   dimensions of children, grandchildren and deeper descendants. When several models
   override the same value, the **outermost** wins; the inner override stays stored and is
   shadowed. Purity is judged on the expression in the file that defines the target, not on
   an override in between. Reading through nested submodels is allowed too (D52). Evaluation
   is built (PR 76); evaluating a middle model on its own still applies its own override.
2. **Cross-model cycles — possible, and reported.** An override is an expression written in
   the container, so a child's value can depend on its container's values (D53, D54). Cycles
   across models are found on the expanded dependency graph and reported with the path
   across instances. Nothing is applied when one is found (D34).
3. **Stale overrides — kept, not applied, flagged.** If the target is edited so the
   override is no longer a pure number, or if the target, a shape or an instance on the way
   is deleted outright, or the field no longer exists, the override is marked stale and the
   user is prompted. It stays in the file; the child's own value is used until the user fixes
   it with `set!` or `unset!`. Never silently dropped or applied. An override on an
   unresolved submodel is kept as well (D51); evaluation ignores both kinds (PR 76).
