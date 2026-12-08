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
- A submodel may refer to its own children but never to its parent (see D30).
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

- Storage format is JSON, file extension `.usm` (details in §8).
- Submodels are saved to their own files and referenced by relative path, never inlined.
- The JSON format is versioned (`format_version`); a file with a newer version is refused.
- Saving writes a temporary file and renames it, so a crash cannot corrupt a model.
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
| D18 | Cross-model cycles detected like in-model cycles | Defensive; in practice impossible, see D30 |
| D19 | Stale overrides flagged and prompted (changed or deleted params) | User control |
| D20 | GUI toolkit: Dear ImGui + GLFW | Lightweight, permissive, cross-platform |
| D21 | Build: CMake + vcpkg; CI on GitHub Actions | Reproducible deps, hosted CI |
| D22 | GUIDs for all referenceable entities; names are display-only | Stable references across renames |
| D23 | GUIDs of deleted entities retained permanently | Clear error messages for dangling refs |
| D24 | Application name: UltraSimple | Working title |
| D25 | Ids are UUIDv4, stored as 32 lowercase hex digits without dashes | Resolves the open GUID-format question |
| D26 | All internal references use UUIDs; names are resolved only at the UI boundary | A rename can never break a reference |
| D27 | Expressions are stored in identity form: `@<uuid>` or `@<uuid>.field`; an identifier without `@` resolves by name | A UUID may start with a digit, so `@` is required; names stay usable for typing and hand-edited files |
| D28 | The UI disallows duplicate names; hand-edited files with duplicates load with a warning, and an ambiguous name in an expression is an error asking the user to rename one entity | Hand edits must never crash the loader |
| D29 | Names of deleted entities may be reused; a reference to a deleted entity reports its old name | Clear messages, no silent rebinding |
| D30 | One dependency graph per model; a submodel may refer to its children, never to its parent; overrides are pure numbers | No cross-model cycles can arise, so no global graph is needed |
| D31 | Files use the `.usm` extension and JSON; `format_version` 1; newer versions refused; unknown fields ignored and not preserved | Simple and predictable |
| D32 | Loading: structural errors are fatal and carry a path such as `shapes[2].dimensions`; entity-level problems skip that entity with a warning; callers must show the warnings before offering to overwrite the file | Hand-edited files load; no silent data loss |
| D33 | Saving writes a temporary file and renames it; output is deterministic (2-space indent, sorted keys, trailing newline) | Crash safety and diff-friendly files |
| D34 | Evaluation is all-or-nothing and errors name the offending parameter or shape | Refines D7 |
| D35 | Roadmap order: text commands (with undo/redo), then submodels, then geometry and graphics | Decided 8 Dec 2026 |
| D36 | The `ultrasimple` executable is a command-line tool for now (`new`, `check`, `version`, `help`) | Headless verification before any UI |
| D37 | In memory, expressions are held in identity form; the command layer converts names to identity form on input and back to names for display (`to_identity_form`, `to_display_form`) | Implements D26 |

---

## 5. Architecture

Modules (as built, with the main types):

- `expr/` — lexer, parser, AST, evaluator. **Done.**
- `core/` — `Document` (entities, name index, tombstones, restore API), `Parameter`,
  `Shape`, `CoordinateSystem`, `Uuid`, `DependencyGraph`, `ModelEvaluator`,
  `QualifiedName`, expression-text rewriting. **Done** for the current scope.
- `io/` — plain-data file mirror (`FileData`), `snapshot()` / `build_document()`,
  atomic file writing, JSON (nlohmann-json). **Done** for format version 1.
- `app/` — command-line front end (`run_cli`). **Minimal.**
- `cmd/` — command parser and command objects (shared with undo). **Next.**
- `geom/` — primitive mesh generation, transforms. Planned.
- `ui/` — window, viewport, panels, sliders, picking. Planned.

Key structures:

- `Document` — owns parameters, shapes, coordinate systems and the tombstone list; submodel
  instances will be added. Entities are held by UUID; names live in an index that tolerates
  duplicates so hand-edited files load.
- `Parameter` — id, name, expression text (identity form), cached value.
- `Shape` — id, name, type, coordinate system id, dimension and position expressions,
  color, opacity, attributes.
- `ModelEvaluator` — builds one dependency graph per model, evaluates in topological order,
  commits only if everything succeeds.
- `Command` — reversible mutation; the single path for all edits and undo/redo (not yet built).

Separation of concerns: a **serializable document** (JSON-shaped) and an **evaluated
scene** (numeric geometry). Undo operates on document mutations; the scene is rebuilt or
patched from the document.

---

## 6. Override conflicts — resolved

The rule "only pure-number parameters may be overridden" removes most conflicts. The
remaining cases are decided:

1. **Multi-level override — not permitted.** A model may override parameters of its
   immediate children only, never grandchildren. This removes precedence ambiguity
   entirely.
2. **Cross-model cycles — treated as ordinary cycles.** Because overrides are pure
   numbers and a child never refers to its parent (D30), such cycles cannot arise; the
   evaluator still reports any cycle it finds.
3. **Stale overrides — flagged and prompted.** If the child parameter is edited so the
   override is no longer a pure number, or if the parameter is deleted outright, the
   override is marked stale and the user is prompted. Never silently dropped or applied.

---

## 7. Expression language

- Grammar: numbers, identifiers, `+ - * /`, unary minus, parentheses, function calls.
- Functions: `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan` (one argument each).
- Angles in degrees; conversion handled at the function boundary so a future unit system
  can replace it without touching the parser.
- Reserved for future: conditionals (`if`, comparisons), unit suffixes.
- Errors: parse errors, unknown identifier, cycle, domain error, division by zero. Messages
  name the parameter or shape that owns the expression.

### 7.1 References

- A reference is a name (`w`, `C1.height`) or an identity reference (`@<uuid>`,
  `@<uuid>.height`). The part before the first dot is the **head**; the rest is handed to
  the entity the head names.
- A name that matches several entities is an error that asks the user to rename one.
- A reference to a deleted entity reports the entity's old name.
- Only parameters are scalars; a shape name alone is not a value.
- Nested references (`a.b.c`) are not supported yet; they arrive with submodels.

### 7.2 Shape fields (usable after `shape.`)

| Shape | Fields (in dimension order) |
|-------|-----------------------------|
| cuboid | `width`, `height`, `depth` |
| pyramid | `width`, `depth`, `height` |
| cone | `radius`, `height` |
| truncated cone | `bottom_radius`, `top_radius`, `height` |
| sphere | `radius` |
| truncated pyramid | none yet (see §16) |

**TODO (design):** finalize grammar (EBNF) and error message format.

---

## 8. File format (version 1)

```json
{
  "format_version": 1,
  "coordinate_systems": [
    {"id": "00000000000000000000000000000001", "name": "origin", "parent": null,
     "transform": "identity"}
  ],
  "parameters": [
    {"id": "00000000000000000000000000000002", "name": "w", "expr": "2.5"}
  ],
  "shapes": [
    {"id": "00000000000000000000000000000003", "name": "C1", "type": "cuboid",
     "coordinate_system": "00000000000000000000000000000001",
     "dimensions": ["@00000000000000000000000000000002",
                    "@00000000000000000000000000000002 * 2", "3"],
     "position": ["0", "0", "0"], "color": "#cccccc", "opacity": 1.0,
     "attributes": {"part": "base", "mass": 12.5}}
  ],
  "tombstones": [
    {"id": "00000000000000000000000000000009", "name": "old_w", "kind": "parameter"}
  ]
}
```

(Real ids are random UUIDv4 values.) Submodels are not part of version 1.

### 8.1 Rules

- Every cross-reference between entities is a UUID; names are labels only.
- Expressions are saved in identity form (D27). A name that is unknown or ambiguous at save
  time is saved as written, and the file still loads.
- The four entity arrays may be absent and then count as empty. Optional shape fields
  (`position`, `color`, `opacity`, `attributes`) have defaults.
- Attribute values are JSON strings or numbers; integers stay integers.
- Coordinate systems may appear in any order.
- Unknown fields are ignored and not preserved (D31).
- Cached evaluation results are never saved.

### 8.2 Load policy (D32)

| Problem | Result |
|---------|--------|
| Invalid JSON, missing or mistyped field, malformed UUID, unknown shape type or entity kind, newer `format_version` | Load fails; the error carries the path in the file |
| Duplicate id, empty name, dangling coordinate system or parent, parent cycle, tombstone clashing with a live entity | That entity is skipped with a warning |
| Duplicate names | Loads; warning asks the user to rename one entity |
| Wrong dimension or position count | Loads; warning |

A skipped entity is lost if the file is saved over. The UI must show the warnings first.

**TODO (design):** schema migration policy for future format versions.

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
- In use: nlohmann/json, GLM. Planned: Dear ImGui, GLFW, GLAD.
- CI: **GitHub Actions** matrix for Linux, Windows and macOS.
- Tests use a small header-only framework (`tests/test_framework.hpp`: `TEST`, `CHECK`,
  `CHECK_NEAR`).
- Libraries: `ultrasimple_expr`, `ultrasimple_core`, `ultrasimple_io`, `ultrasimple_app`;
  the `ultrasimple` executable and `ultrasimple_tests` link `ultrasimple_app`.

### 11.1 Command line

```
ultrasimple new <file.usm>     create an empty model (never overwrites)
ultrasimple check <file.usm>   load, evaluate, print parameters and shape dimensions
ultrasimple version | help
```

Exit status: 0 ok, 1 usage or file error, 2 invalid model file, 3 model does not evaluate.

---

## 12. Milestones

| # | Milestone | State |
|---|-----------|-------|
| 1 | Expression engine, dependency graph, cycle detection | Done (PR 1) |
| 2 | Document model with UUID identity, tombstones, name resolution | Done (PR 2) |
| 3 | Model evaluator, qualified names | Done (PR 3) |
| 4 | JSON persistence, `@uuid` references | Done (PR 4) |
| 5 | Identity form on save, command-line tool, PROJECT.md refresh | This PR |
| 6 | **Text commands** to add and manipulate geometry, with undo/redo | Next |
| 7 | Submodels: references, overrides, hides, reload prompt | After 6 |
| 8 | Geometry generation (meshes, 4x4 transforms) | After 7 |
| 9 | Graphics: viewport, camera, GUI panels and sliders | After 8 |
| 10 | Polish: attributes UI, colors, opacity, config file | Last |

---

## 13. Session protocol

- Start: upload PROJECT.md; state the goal for the session.
- During: resolve open TODOs; append decisions to §4.
- End: update §14 Status; regenerate PROJECT.md for download.

---

## 14. Status

- Milestones 1–5 are complete once this PR merges. CI passes on Linux, Windows and macOS.
- A model can be created, saved, loaded and evaluated headlessly through the command-line
  tool; there is no editing interface yet.
- Next: Milestone 6, text commands. Needs the design decisions in §16 first.

---

## 15. TODO (user)

- [X] Decide override conflict handling (§6, cases 1–3).
- [X] Confirm GUI toolkit (§10) — Dear ImGui + GLFW.
- [X] Confirm CI / dependency management (§11) — GitHub Actions + vcpkg.
- [X] Additional primitives / attributes — GUID scheme adopted.
- [X] Preferred application name — UltraSimple.
- [X] Decide whether GUIDs are UUIDv4 or short random strings — UUIDv4 (D25).

### Remaining

- [ ] Confirm license (MIT, Apache-2.0, or other).

---

## 16. Open design questions (TODO design)

Needed before or during Milestone 6 (text commands):

1. **Command grammar.** Syntax for adding shapes, setting parameters and dimensions,
   renaming, deleting, and moving shapes between coordinate systems. Inline expressions
   are allowed (D10).
2. **Coordinate-system transforms.** Today a transform is an opaque string and only
   `identity` is meaningful. Shift and rotate need a defined, parametric form.
3. **Naming.** Which names may a user type? Names that are not plain identifiers
   (letters, digits, `_`, not starting with a digit) cannot be written in an expression.
   Also the auto-name scheme (`C15`) and whether counters are per kind.
4. **Current coordinate system.** How a command chooses where a new shape is placed.
5. **Truncated pyramid.** Its five dimensions have no field names yet.
6. **Qualified identifiers.** Eventually resolve only the head and pass the rest to the
   named shape or submodel, and use a structured type instead of a string.

---

## 17. Known limitations

- Until the command layer exists, code that builds a `Document` with name text must convert
  expressions with `to_identity_form`. A name whose entity is deleted before saving is saved
  as written and reports "unknown name" instead of "deleted entity".
- `Document::resolve_qualified` is a leftover and will be removed.
- Entities skipped on load are lost if the file is saved over (the UI must warn).
- The atomic save falls back to remove-then-rename where the platform will not rename over
  an existing file.
- `json_format.cpp` is the only code that touches nlohmann-json; it is covered by CI tests.
