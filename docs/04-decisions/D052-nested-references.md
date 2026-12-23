# D52 — Nested references

Status: Accepted

## Decision

**Nested references.** A reference is a head followed by a path of segments; each segment is resolved in the scope the previous one names. `leg.height` reads a parameter of submodel `leg`; `leg.foot.width` reads a dimension of a shape in it; `a.b.height` reads through nested submodels. Reads go through any depth, and so do overrides and hides (D55). The value seen is the one after the instance's overrides (D54). Identity form uses UUIDs for every segment that names an entity: `@<submodel>.@<parameter>`, `@<submodel>.@<shape>.width`, `@<a>.@<b>.@<parameter>`; field names such as `width` stay text (D27). Users type and see names; the translation uses the loaded child. A reference into an unresolved submodel is an error that says so; a name that matches several entities in the child is an ambiguity error that names the child file; a reference to something deleted in the child reports its old name from the child's tombstones. The string-typed `QualifiedName` is replaced by a structured `Reference` type. Decided 14 Dec 2026; resolves §16 item 2; reads built in PR 65

## Rationale

Renames inside a child cannot break a reference (D26); reads need no new concept beyond the path
