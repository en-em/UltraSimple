# PROJECT.md — UltraSimple (ME)

> Single source of truth for the UltraSimple project. Update this file at the end of
> each session and re-upload it at the start of the next. Sections marked **TODO (user)**
> are for you to fill in; sections marked **TODO (design)** are open design questions
> we will resolve together.

---

## 1. How to use this document

- This file carries all context between sessions. Each session begins by reading it.
- At the end of a session, the "Status" and "Decision log" sections are updated.
- Do not delete resolved decisions; append to the log so history is preserved.
- The spec below is the authoritative, clarified version. The original `zz.md` is superseded.

---

## 2. Project overview

UltraSimple (formerly "ME") is a simple, parametric, hierarchical, interactive 3D model
editor written in C++. It supports simple solid primitives and their placement relative
to coordinate systems. There is no CSG: shapes may intersect but are never merged into
new solids.

Design pillars:

- **Simple** — a small set of primitives, no boolean geometry.
- **Parametric** — dimensions and transforms are symbolic expressions over named parameters.
- **Hierarchical** — models embed other models by reference, with local overrides.
- **Interactive** — live graphical feedback, text commands, and on-screen editing.

---

## 3. Functional requirements (clarified)

### 3.1 Primitives

Supported solids: cuboid (rectangular parallelepiped), pyramid with rectangular base,
truncated pyramid, cone, truncated cone, sphere. The set is extensible.

### 3.2 Coordinate systems

- Models contain named coordinate systems that can be shifted and rotated arbitrarily
  relative to one another.
- Every new empty model automatically contains one initial coordinate system, Z-up,
  right-handed.
- Shapes are placed relative to a selected coordinate system.
- All absolute placements are computed and stored as 4x4 transformation matrices.

### 3.3 Parameters and expressions

- Named scalar parameters supplied by the user.
- Shape dimensions (e.g. `C1.height`) are also usable as parameters.
- Expressions support: `+ - * /`, parentheses, `sqrt`, `sin`, `cos`, `tan`, `asin`,
  `acos`, `atan`. Angles are in **degrees**. Lengths are in **metres**.
- Conditionals are out of scope for now but the grammar must leave room for them.
- Unit handling is out of scope; the expression layer must be structured so units can be
  added later (see §7).
- Parameter values are themselves expressions and may reference other parameters.
- Cycles in the dependency graph must be detected and reported as errors.

### 3.4 Parametric evaluation

- Dimensions, transform components, etc. are stored symbolically, not as numbers.
- Numeric evaluation happens when needed: on model load and on each parameter change.
- On a numeric error (division by zero, domain error, negative radius), report the error
  and revert the change.
- Only affected nodes are re-evaluated (topological order over the dependency DAG).

### 3.5 Hierarchy and submodels

- A model may include another model as a subobject **by reference** (relative path).
- The container holds a copy of the submodel's **regenerated geometry**, not its full
  symbolic model. The copy may differ from the original because of parameter overrides.
- The container may override parameters of the contained model and selectively hide shapes.
- Overrides and hides affect only the copy inside the container, never the file on disk.
- Only parameters whose expressions are **pure numbers** may be overridden.
- Parameters that have dependents may still be overridden; dependents re-evaluate.
- **Overrides apply only to immediate children.** A model may not override parameters of
  a grandchild or deeper descendant.
- Changes on disk are tracked **per session** only (open documents). If a referenced file
  changes on disk, prompt the user to reload; never silently update and never overwrite.
- Live file watching / reload UX is deferred (see §14).

### 3.6 Interactivity

- Add/remove shapes, change parameters; changes reflect immediately in the display.
- Text commands, e.g. `cuboid C1 size=(1,2,3) position=(0,0,0)`, `delete C1`.
  Command syntax is not fixed; expressions are allowed inline.
- GUI alternative: select a shape, edit parameters on-screen.
- User parameters can be driven by a slider.
- Built-in dimensions (e.g. height) can be edited by selecting the shape, then the dimension.
- Deleting a shape that others depend on: show the full transitive set of dependents and
  delete them only after confirmation. (Freeze-instead-of-delete is a nice-to-have.)
- Undo/redo covers all changes; per document, per session, no depth limit.
- Free camera: rotate/pan/zoom from any direction.

### 3.7 Appearance and attributes

- Shapes have color and opacity.
- Shapes may carry arbitrary attributes (string or number values). Attributes are stored
  and editable but otherwise unused by UltraSimple. No namespacing.

### 3.8 Persistence

- Storage format is JSON.
- Submodels are saved to their own files and referenced by relative path, never inlined.
- The JSON format is versioned (`format_version`).
- View state / UI layout may be saved in a separate config file (deferred).

### 3.9 Technical constraints

- C++ (target C++20), cross-platform: Linux, Windows, macOS.
- Compilers: gcc, clang, MSVC.
- Freely available, mature libraries only.
- Build system: CMake with **vcpkg** for dependencies (no `FetchContent` unless a package
  is unavailable in vcpkg).
- Target scale: up to ~100 primitive shapes in a hierarchy; full rebuild per edit is
  acceptable but incremental re-evaluation is preferred.

---

## 4. Decision log

| # | Decision | Rationale |
|---|----------|-----------|
| D1 | Expressions limited to arithmetic, sqrt, trig (deg) | Matches stated scope; grammar extensible |
| D2 | Scalars only | Sufficient; vectors can be added later |
| D3 | Cycle detection required | Prevents infinite evaluation |
| D4 | Transitive dependent deletion with confirmation | Explicit, safe |
| D5 | Only pure-number parameters overridable | Avoids most override conflicts |
| D6 | Relative paths for submodels | Folder-portable hierarchies |
| D7 | Evaluate on load and on change; revert on error | Predictable, safe |
| D8 | Undo/redo per document, session-only, unbounded | Simple and sufficient |
| D9 | Metres, degrees, right-handed, Z-up | Fixed conventions |
| D10 | Free-form command language with inline expressions | Flexibility |
| D11 | Attributes: string or number, per shape, no namespaces | Simple |
| D12 | Target ~100 primitives | Keeps performance budget modest |
| D13 | Avoid heavyweight GUI toolkits (no Qt) | Lightweight, easy cross-platform builds |
| D14 | Container stores regenerated geometry only | Decouples from child's symbolic model |
| D15 | Disk changes prompt reload, never silent | User control, no data loss |
| D16 | Single PROJECT.md as session handoff | Simplicity |
| D17 | No multi-level overrides; immediate children only | Removes precedence ambiguity |
| D18 | Cross-model cycles detected like in-model cycles | One global dependency DAG |
| D19 | Stale overrides flagged and prompted (changed or deleted params) | User control |
| D20 | GUI toolkit: Dear ImGui + GLFW | Lightweight, permissive, cross-platform |
| D21 | Build: CMake + vcpkg; CI on GitHub Actions | Reproducible deps, hosted CI |
| D22 | GUIDs for all referenceable entities; names are display-only | Stable references across renames |
| D23 | GUIDs of deleted entities retained permanently | Clear error messages for dangling refs |
| D24 | Application name: UltraSimple | Working title |

---

## 5. Proposed architecture

Modules (names indicative):

- `core/` — document model, parameters, expressions, dependency graph.
- `expr/` — lexer, parser, AST, evaluator, cycle detection.
- `geom/` — primitive mesh generation, transforms.
- `io/` — JSON load/save, submodel resolution, format versioning.
- `cmd/` — command parser and command objects (shared with undo).
- `ui/` — window, viewport, panels, sliders, picking.
- `app/` — wiring, document lifecycle, multi-window support.

Key structures:

- `Document` — owns parameters, shapes, coordinate systems, submodel instances, GUID registry.
- `Param` — GUID, display name, expression AST, cached numeric value, dependents set.
- `Shape` — GUID, display name, type, transform expression, dimension expressions, color,
  opacity, attributes.
- `SubmodelInstance` — GUID, relative path, override map (GUID → expression), hidden-GUID set,
  regenerated geometry.
- `Command` — reversible mutation; the single path for all edits and undo/redo.

Separation of concerns: a **serializable document** (JSON-shaped) and an **evaluated
scene** (numeric geometry). Undo operates on document mutations; the scene is rebuilt or
patched from the document.

---

## 6. Override conflicts — resolved

The rule "only pure-number parameters may be overridden" removes most conflicts. The
remaining cases are now decided:

1. **Multi-level override — not permitted.** A model may override parameters of its
   immediate children only, never grandchildren. This removes precedence ambiguity
   entirely.
2. **Cross-model cycles — treated as ordinary cycles.** Overrides are nodes in the same
   global dependency DAG as in-model parameters. Detect and report identically.
3. **Stale overrides — flagged and prompted.** If the child parameter is edited so the
   override is no longer a pure number, or if the parameter is deleted outright, the
   override is marked stale and the user is prompted. Never silently dropped or applied.

---

## 7. Expression language (draft)

- Grammar: numbers, identifiers, `+ - * /`, unary minus, parentheses, function calls.
- Functions: `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`.
- Angles in degrees; conversion handled at the function boundary so a future unit system
  can replace it without touching the parser.
- Reserved for future: conditionals (`if`, comparisons), unit suffixes.
- Errors: parse errors, unknown identifier, cycle, domain error, division by zero.

**TODO (design):** finalize grammar (EBNF) and error message format.

---

## 8. JSON format (sketch)

```json
{
  "format_version": 1,
  "name": "example",
  "coordinate_systems": [
    {"guid": "cs0", "parent": null, "transform": "identity"}
  ],
  "parameters": [
    {"guid": "p1", "name": "w", "expr": "2.0"}
  ],
  "shapes": [
    {"guid": "s1", "name": "C1", "type": "cuboid", "cs": "cs0",
     "size": ["w", "w*2", "3"], "position": ["0","0","0"],
     "color": "#cccccc", "opacity": 1.0, "attributes": {"part": "base"}}
  ],
  "submodels": [
    {"guid": "m1", "path": "parts/bracket.json", "cs": "cs0",
     "overrides": {"p1": "5"}, "hidden": ["s2"]}
  ],
  "tombstones": ["s9", "p7"]
}
```

### 8.1 Identifiers

- Every referenceable entity (shape, parameter, coordinate system, submodel instance)
  carries a GUID, stored in JSON.
- The UI displays user-friendly names. If the user supplies a name, use it; otherwise
  generate a model-local name such as `C15`.
- GUIDs of deleted entities are retained permanently in a `tombstones` list so dangling
  references produce a clear error rather than a silent failure.

**TODO (design):** GUID format (UUIDv4 vs. short random), schema migration policy.

---

## 9. Undo/redo

- Command pattern: every mutation is a `Command` with `apply()` and `revert()`.
- Text commands, GUI edits, and overrides all produce commands.
- Per-document stacks; cleared when the document closes; no depth limit.
- Compound commands group multi-step operations (e.g. cascade delete).

---

## 10. UI and toolkit

- **Confirmed:** Dear ImGui + GLFW + OpenGL.
- Rendering: simple forward renderer; picking via ray-cast against primitive bounds.
- Panels: shape tree, parameter list with sliders, property editor, command console.

---

## 11. Build and tooling

- CMake, C++20, warnings-as-errors in CI.
- Dependencies via **vcpkg** (manifest mode). No `FetchContent` unless a package is
  unavailable in vcpkg.
- Planned dependencies: nlohmann/json (JSON), GLM (math), Dear ImGui, GLFW, GLAD.
- CI: **GitHub Actions** matrix for Linux (gcc, clang), Windows (MSVC), macOS (clang).
- Unit tests for the expression evaluator, dependency graph, and JSON round-trip.

---

## 12. Milestones

1. Expression engine + dependency graph + cycle detection (headless, tested).
2. Document model + JSON load/save + submodel resolution.
3. Geometry generation for all primitives + transforms.
4. Minimal viewport and camera.
5. Command layer + undo/redo.
6. GUI editing panels and sliders.
7. Submodel overrides, hides, reload prompt.
8. Polish: attributes, colors, opacity, config file.

---

## 13. Session protocol

- Start: upload PROJECT.md; state the goal for the session.
- During: resolve open TODOs; append decisions to §4.
- End: update §14 Status; regenerate PROJECT.md for download.

---

## 14. Status

- Requirements reviewed and clarified; all user TODOs resolved.
- Architecture proposed; no code written yet.
- Repository created with build skeleton and CI.
- Next: finalize expression grammar (EBNF), then Milestone 1.

---

## 15. TODO (user)

- [X] Decide override conflict handling (§6, cases 1–3).
- [X] Confirm GUI toolkit (§10) — Dear ImGui + GLFW.
- [X] Confirm CI / dependency management (§11) — GitHub Actions + vcpkg.
- [X] Additional primitives / attributes — GUID scheme adopted.
- [X] Preferred application name — UltraSimple.

### Remaining

- [ ] Confirm license (MIT, Apache-2.0, or other).
- [ ] Decide whether GUIDs are UUIDv4 or short random strings.
