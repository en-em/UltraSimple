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
- Work items are tracked on GitHub: milestones for the roadmap and issues for tasks and open
  design questions (see §12 and §16). This file keeps the spec and the decision log; an issue
  links to a decision by its D-number, and a decision is recorded here when an issue is settled.
- Parts of the text describe designed but unbuilt behaviour; they are marked **Planned**.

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

Supported solids: box (rectangular parallelepiped; formerly called "cuboid"), pyramid with
rectangular base, truncated pyramid, cone, truncated cone, sphere. The set is extensible.
Only the box can be created from text commands so far.

### 3.2 Coordinate systems

- Models contain named coordinate systems that can be shifted and rotated arbitrarily
  relative to one another.
- A coordinate system is placed relative to its parent by a **shift** (x, y, z) followed by
  a **rotation** about X, then Y, then Z (degrees). All six components are expressions;
  `identity` means all zeros (D39).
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
- Cycles in the dependency graph must be detected and reported as errors, including cycles
  that cross models through overrides (D54).

### 3.4 Parametric evaluation

- Dimensions, transform components, etc. are stored symbolically, not as numbers.
- Numeric evaluation happens when needed: on model load and on each parameter change.
- On a numeric error (division by zero, domain error, negative radius), report the error
  and revert the change.
- Only affected nodes are re-evaluated (topological order over the dependency DAG).

### 3.5 Hierarchy and submodels

- A model may include another model as a subobject **by reference** (relative path). The
  path is relative to the folder of the container's file, never to the current working
  directory (D50). The same file may be included several times under different names; each
  instance is independent.
- The container holds a copy of the submodel's **regenerated geometry**, not its full
  symbolic model. The copy may differ from the original because of overrides.
- The container may override **parameters and shape dimensions** of the contained model, at
  any depth, with **expressions**, and selectively hide shapes at any depth (D53, D55). The
  storage is built (PR 71); evaluation and the commands are **Planned**.
- Overrides and hides affect only the copy inside the container, never the file on disk.
- Only values whose expressions are **pure numbers** in the file that defines them may be
  overridden: a parameter, or a shape dimension such as `foot.width` (D5, D55). The override
  itself is an expression of the container's scope: it may use the container's parameters
  and the values of its children (D53).
- Values that have dependents may still be overridden; dependents re-evaluate.
- **Overrides and hides reach any depth** (D55). A model may override a parameter or a
  dimension of a grandchild or a deeper descendant, and hide its shapes, with
  `set! foo.bar.baz.box1.height = param1`. An override applies to that one chain of instances,
  so the same file included twice stays independent. When several models override the same
  value, the one written in the **outermost** model wins (D55). Values may also be **read**
  through nested submodels (`a.b.height`, D52).
- **`set` on a name inside a submodel edits the model that name leads to**, and its names are
  resolved in that model, as if it were open in a window of its own (D56):
  `set foo.bar.baz.box1.height = 42` changes the file of `baz`, while
  `set! foo.bar.baz.box1.height = 42` changes only the container's override. **Planned.**
- A child's own expressions refer only to names inside the child. Its values can still
  depend on its container, because an override replaces a child parameter with an expression
  written in the container. Cycles can therefore cross models; they are detected and
  reported (D54).
- A submodel whose file is missing or invalid stays in the container as **unresolved**; it is
  kept and saved, never dropped (D51).
- Changes on disk are tracked **per session** only (open documents). If a referenced file
  changes on disk, prompt the user to reload; never silently update and never overwrite.
- Live file watching / reload UX is deferred (see §14).

### 3.6 Interactivity

- Add/remove shapes, change parameters; changes reflect immediately in the display.
- Text commands, e.g. `box C1 size=(1,2,3) position=(0,0,0)`, `delete C1` (the language is
  described in §9.1). Expressions are allowed inline.
- GUI alternative: select a shape, edit parameters on-screen.
- User parameters can be driven by a slider.
- Built-in dimensions (e.g. height) can be edited by selecting the shape, then the dimension.
- Deleting a shape that others depend on: show the full transitive set of dependents and
  delete them only after confirmation. (Freeze-instead-of-delete is a nice-to-have.)
- Undo/redo covers all changes; per document, per session, no depth limit.
- Free camera: rotate/pan/zoom from any direction.

### 3.7 Appearance and attributes

- Shapes have color (`#rrggbb`) and opacity (0 to 1); both can be set from text commands.
- The model itself, its shapes and (later) its submodels may carry arbitrary attributes:
  (name, value) pairs. Values are always **text**; UltraSimple never interprets, evaluates
  or converts them. Names are free-form (not empty, no whitespace, no `=`) and are not
  namespaced; the name of a model attribute also cannot contain a dot. Attributes are
  stored, shown by `list` and edited with `attr` and `unattr` (D47, D49).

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
| D5 | Only pure-number values are overridable: a parameter or, from D55, a shape dimension, whose expression in the file that defines it has no references. So `3`, `-3`, `2*3` and `sqrt(4)` qualify, and `w`, `w * 2` and `leg.width` do not. The override value is an expression (D53). Kept unchanged on 22 Dec 2026 when overrides were extended to any depth | Avoids most override conflicts |
| D6 | Relative paths for submodels | Folder-portable hierarchies |
| D7 | Evaluate on load and on change; revert on error | Predictable, safe |
| D8 | Undo/redo per document, session-only, unbounded | Simple and sufficient |
| D9 | Metres, degrees, right-handed, Z-up | Fixed conventions |
| D10 | Free-form command language with inline expressions | Flexibility |
| D11 | Attributes: string or number, per shape, no namespaces (superseded by D47: values are text only) | Simple |
| D12 | Target ~100 primitives | Keeps performance budget modest |
| D13 | Avoid heavyweight GUI toolkits (no Qt) | Lightweight, easy cross-platform builds |
| D14 | Container stores regenerated geometry only | Decouples from child's symbolic model |
| D15 | Disk changes prompt reload, never silent | User control, no data loss |
| D16 | Single PROJECT.md as session handoff | Simplicity |
| D17 | **Superseded by D55.** It said: no multi-level overrides or hides; immediate children only. Lifted on 22 Dec 2026: with overrides evaluated in the container's scope (D54), the precedence question has a simple answer, the outermost override wins (D55) | It removed precedence ambiguity; D55 settles it instead |
| D18 | Cross-model cycles detected like in-model cycles | Possible through overrides (D54); the expanded graph finds them |
| D19 | Stale overrides flagged and prompted (changed or deleted params); they stay in the file and are not applied (D53) | User control |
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
| D30 | **Superseded by D54.** It said: one dependency graph per model; a submodel may refer to its children, never to its parent; overrides are pure numbers; so no cross-model cycles can arise. That fails once an override is an expression: an override replaces a child parameter with an expression written in the container, so a child's value can depend on its container's values. What stays true: a child's own expressions refer only to names inside the child | Redone on 14 Dec 2026 after the counter-example in D54 |
| D31 | Files use the `.usm` extension and JSON; `format_version` 1; newer versions refused; unknown fields ignored and not preserved | Simple and predictable |
| D32 | Loading: structural errors are fatal and carry a path such as `shapes[2].dimensions`; entity-level problems skip that entity with a warning; callers must show the warnings before offering to overwrite the file | Hand-edited files load; no silent data loss |
| D33 | Saving writes a temporary file and renames it; output is deterministic (2-space indent, sorted keys, trailing newline) | Crash safety and diff-friendly files |
| D34 | Evaluation is all-or-nothing and errors name the offending parameter or shape | Refines D7 |
| D35 | Roadmap order: text commands (with undo/redo), then submodels, then geometry and graphics | Decided 8 Dec 2026 |
| D36 | The `ultrasimple` executable is a command-line tool (`new`, `check`, `edit`, `run`, `version`, `help`) | Headless verification before any UI |
| D37 | In memory, expressions are held in identity form; the command layer converts names to identity form on input and back to names for display (`to_identity_form`, `to_display_form`) | Implements D26 |
| D38 | The primitive `cuboid` is renamed `box`; the file value is `"box"`. File format version stays 1 and is changed in place until the first deployment; files with `"cuboid"` or the old `transform` field no longer load | Shorter name; no users yet, so no migration |
| D39 | A coordinate system stores `shift` and `rotate`, three expressions each, default zero. Rotation order is X, then Y, then Z, in degrees, applied after the shift. `identity` means all zeros and cannot be combined with `shift` or `rotate` | Replaces the opaque `transform` string |
| D40 | Text command language of §9.1: `param`, `box`, `cs`, `set`, `rename`, `delete`, `move`, `use`, `list`, `undo`, `redo`, `save`, `quit`, `help` (`attr` and `unattr` were added by D48 and D49, `sub` by D50; `set!`, `unset!`, `hide` and `show` are designed in D53 and D55, and `set` on a name inside a submodel in D56). Names are optional on creation; `param` always needs `=`; blank lines and lines starting with `//` are ignored | Resolves §16 items 1, 3 and 4 |
| D41 | Automatic names are `<prefix><lowest free number>`; the prefixes (`box`, `CS`, `param` by default) come from a per-user `config.json`, overridable with `--config <file>`; an invalid prefix is ignored with a warning | Full-word defaults; users can pick their own |
| D42 | `edit` is interactive; `run <model> <script>` is not and never prompts. `run` stops at the first error, reports `script:line`, and exits with status 4. Nothing is saved without `save`. No terminal detection | Predictable automation |
| D43 | Undo and redo restore whole-document snapshots (`snapshot()` / `build_document()`); a command that fails, or leaves a model that does not evaluate, is rolled back the same way. `use` is not part of the history. This replaces the Command-pattern wording of §9 and refines D8 | Documents are small (about 100 shapes); one mechanism covers every edit, including cascading deletes |
| D44 | `delete X` removes X and everything that cannot exist without it: shapes, submodels and child systems placed in a deleted coordinate system, and anything whose expressions reference a deleted entity, transitively. `edit` lists them and asks; `run` fails unless `force` is given. The root coordinate system cannot be deleted. Implements D4 | Never leaves dangling references |
| D45 | `move <shape> to <cs>` changes only the coordinate system; the shape's local expressions keep their meaning | Simple and predictable |
| D46 | Color is `#rrggbb` (stored in lower case) and opacity is a number from 0 to 1; both can be set with `box` and `set` | Prepares for graphics |
| D47 | Attribute values are **text only**. A file that holds a number loads with the number converted to text (its text form as parsed by the JSON library) and a warning; saving always writes text. Booleans, null, arrays and objects are a load error with a path. Opened as undecided and resolved on 9 Dec 2026; supersedes D11. Applies to shape and model attributes (D49) | The user chose text only; one type is simplest to store, edit and show |
| D48 | First attribute commands, on shapes only: `attr <shape> <key> = <value>` and `unattr <shape> <key>`. The value is the rest of the line after `=`, trimmed; double quotes keep leading or trailing spaces and allow `\"` and `\\`; `""` is an empty value. A key is not empty and has no whitespace or `=`. Values are never evaluated and renames never change them. `list` prints attributes under their shape, quoted when needed so the text can be typed back. The two-word syntax was replaced by D49 on 10 Dec 2026 | Plain text round-trips; free-form values need no escaping in the common case |
| D49 | The model itself carries attributes too. `attr key = value` and `unattr key` act on the model; `attr shape.key = value` and `unattr shape.key` act on a shape, replacing the two-word form of D48 (the old form is rejected with a hint). The shape is the part before the first dot, so a shape's key may contain dots; a model key cannot. A model attribute may share its name with an entity. In the file the model's attributes are a top-level `attributes` object with the rules of D47; a number there loads with the warning `model: attribute 'k' was a number; it is now text`. `list` shows an `Attributes:` section after the shapes when the model has any. Submodels get the same commands with milestone 7 | Uniform syntax for every holder of attributes; dots are free in shape keys but must stay unambiguous for the model |
| D50 | Adding a submodel: `sub <name> [<path>] [in=<cs>]` (section 9.3). The name is required and must be unique. If the path is omitted it is `<name>.usm`; a path that is given is used exactly as written. **A relative path is resolved against the folder of the container's file, never the current working directory**; the container file is made absolute once when it is opened, so `edit` and `run` agree wherever they are started. The path is stored as written with `\` turned into `/`; absolute paths, drive letters and empty paths are rejected; `..` is allowed. The path may be quoted like an attribute value. The instance sits at the origin of the coordinate system given by `in=` (default: the working one); offsets and rotations come from a coordinate system. Decided 10 Dec 2026; built in PR 29 | Folder-portable hierarchies (D6); the same result from any shell folder; one placement mechanism |
| D51 | A submodel whose file is missing, unreadable, invalid or cyclic is kept as **unresolved**: it stays in the container with its name, path and coordinate system, it is saved unchanged, and loading prints a warning that names the path and the reason. It contributes no geometry and cannot be overridden or referred to until it resolves. The `sub` command itself still fails if the file cannot be loaded and evaluated. The reload prompt (D15) is the way to resolve it. Decided 10 Dec 2026; refines D32 for submodels; built in PR 31. Include cycles are found by file identity, not by path text (§9.3) | Saving a container must never lose an instance because a file was moved |
| D52 | **Nested references.** A reference is a head followed by a path of segments; each segment is resolved in the scope the previous one names. `leg.height` reads a parameter of submodel `leg`; `leg.foot.width` reads a dimension of a shape in it; `a.b.height` reads through nested submodels. Reads go through any depth, and so do overrides and hides (D55). The value seen is the one after the instance's overrides (D54). Identity form uses UUIDs for every segment that names an entity: `@<submodel>.@<parameter>`, `@<submodel>.@<shape>.width`, `@<a>.@<b>.@<parameter>`; field names such as `width` stay text (D27). Users type and see names; the translation uses the loaded child. A reference into an unresolved submodel is an error that says so; a name that matches several entities in the child is an ambiguity error that names the child file; a reference to something deleted in the child reports its old name from the child's tombstones. The string-typed `QualifiedName` is replaced by a structured `Reference` type. Decided 14 Dec 2026; resolves §16 item 2; reads built in PR 65 | Renames inside a child cannot break a reference (D26); reads need no new concept beyond the path |
| D53 | **Overrides and hides.** `set! <path> = <expr>` overrides a parameter or a shape dimension of a child, at any depth (D55); `unset! <path>` clears the override; `hide <path>` and `show <path>` hide and show a shape of a child. The `!` marks the intent: `set!` changes only the container's copy and fails with a hint to use `set` on a name that is not inside a submodel, while `set` on a name inside a submodel edits that model (D56). The overridden value must be a pure number in the file that defines it (D5). The override value is an **expression** written in the container's scope: the container's parameters and the values of its children, including other instances (D52). In the file each `submodels` entry gets `overrides` and `hidden` lists keyed by a path of UUIDs (D55), each entry also carrying the name as a label for messages when the child is unavailable (§8.3). Names are what users enter and see; UUIDs are stored (D26). An override whose target was deleted in the child, or is no longer a pure number there, is **stale**: it stays in the file, is not applied (the child's own value is used), and is flagged in `list` and with a load warning until the user fixes it with `set!` or `unset!` (D19). Overrides and hides are part of the document snapshot, so undo and redo cover them (D43); deleting a submodel deletes them. Decided 14 Dec 2026; resolves §16 item 6. Refined on 22 Dec 2026 by D55 (any depth, dimensions) and D56 (`set` inside a submodel); where they differ, D55 and D56 apply. Storage and the stale check on load built in PR 71 | One dedicated verb keeps overrides distinct from local parameters; UUID keys survive renames |
| D54 | **Evaluation across models.** There is one dependency graph per top-level model, expanded over its submodel instances: each resolved instance contributes copies of the child's parameter and dimension nodes, keyed by the chain of instance UUIDs and expanded recursively, so the same file included twice gives independent copies. An expression is resolved in the scope where it was written: a child's expressions see only the child's names, an override expression sees the container's. An override replaces the expression of the target parameter or dimension in that instance's copy. The expansion also follows override paths, so a deep target is expanded even when no expression reads from it (D55). Because of overrides a child's value can depend on its container's values, so **cycles can span models**: if the child has `height = width`, the container may set `child.width = 42` and `height` becomes 42, but `child.width = child.height` is a cycle. The topological sort over the expanded graph finds such cycles and the error shows the path across instances, for example `p -> leg.width -> leg.height (override) -> p`. Evaluation stays all-or-nothing (D34). `ModelEvaluator` does no file access; the session hands it the loaded child documents. Supersedes the graph part of D30; D18 stands. Decided 14 Dec 2026. Built so far (PR 65): the graph expands over the instances that expressions read from; overrides are not evaluated yet | The earlier "no cross-model cycles" argument assumed number-only overrides; with expression overrides the graph has to span instances |
| D55 | **Overrides and hides at any depth, and on dimensions.** Anything that a reference can name (D52) can be overridden: a parameter or a shape dimension of a child, a grandchild or deeper, for example `set! foo.bar.baz.box1.height = param1`; a shape at any depth can be hidden. The target is stored in the container's `submodels` entry as a path of identities: the ids of the instances to pass through, then a parameter id, or a shape id and a field name (§7.2). Examples: `@<bar>.@<baz>.@<param>`, `@<bar>.@<baz>.@<box1>.height`; a hide ends in a shape id. Only the field name stays text (D27). The expression is evaluated in the **container's** scope, so it may use the container's parameters and children; a child's own expressions still see only the child's names (D54). An override applies to that chain of instances only, so the same file included twice stays independent. **Precedence:** if several models override the same value, the one written in the outermost model wins; the inner override stays stored, unchanged, and is shadowed. **Purity** (D5) is judged on the expression in the file that defines the target, not on an override made by a model in between. **Stale** (D19, D53) also covers an instance or shape deleted on the way, a field that no longer exists and a dimension that is no longer a pure number; a file on the way that cannot be read makes the submodel unresolved (D51), and its entries are kept and reported. Names are what users type and see. Supersedes D17. Decided 22 Dec 2026; storage and stale detection built in PR 71 | Anything that can be named can be changed; outermost-wins removes the ambiguity that D17 avoided |
| D56 | **`set` resolves names in the target model.** In `set <path> = <value>` the path is split at the last submodel it passes through, and the command is carried out in that model as if the model were open in a window of its own and the command were typed there. `set foo.bar.baz.box1.height = 42` edits the model of `baz`. `set foo.bar.baz.box1.height = param1` looks `param1` up in `baz` and fails if `baz` has no such name, with a hint that `set!` evaluates its value in the current model instead (D55). The edit changes the **file** of that model, so every instance of it, wherever it is included, changes; the message says which file changed and how many instances of it the current model has. A command that names things in two different models is an error. Several models can change in one command, so the session keeps a **workspace**: the models it has opened, each with its document, its saved state and a dirty flag, served to the evaluator and the scene from memory, so unsaved edits of a child are seen by its containers. For now a session has one history: an entry holds the snapshots of every model the command changed, and `undo` restores them all (D43). `save` writes every changed model, and `quit` warns and names the unsaved ones. A command is all-or-nothing across models: the edited model and the current model must both still evaluate, or nothing changes (D34). Other editing commands (`rename`, `delete`, `move`, `attr`) will take hierarchical names by the same rule later. Editing several models in separate windows is future work ([#72](https://github.com/en-em/UltraSimple/issues/72)). Implementation: [#74](https://github.com/en-em/UltraSimple/issues/74). Decided 22 Dec 2026; **Planned** | The same meaning as editing the model on its own; no name is silently captured from another model |

---

## 5. Architecture

Modules (as built, with the main types):

- `expr/` — lexer, parser, AST, evaluator. **Done.**
- `core/` — `Document` (entities, name index, tombstones, restore API, model attributes),
  `Parameter`, `Shape`, `CoordinateSystem`, `Submodel` (with its overrides and hides),
  `Uuid`, `DependencyGraph`, `ModelEvaluator`, `Reference`, `ChildSource`, expression-text
  rewriting, `is_pure_expression` and `dimension_field_index`. **Done** for the current scope.
- `io/` — plain-data file mirror (`FileData`), `snapshot()` / `build_document()`,
  atomic file writing, JSON (nlohmann-json). **Done** for format version 1.
- `cmd/` — command parser (`parse_line`), the attribute syntax (`attribute_text`), submodel
  path rules (`submodel_path`), the child-file check (`submodel_check`, which also finds
  stale overrides and hides), automatic names, config loading, appearance helpers (color,
  opacity), `FileChildSource` (loads child files for the evaluator) and `Session`, which
  applies commands to a `Document` with undo/redo. **Done** for boxes, coordinate systems,
  parameters, attributes and adding submodels.
- `app/` — command-line front end: `run_cli`, plus the interactive loop (`run_edit`) and the
  script runner (`run_script`). **Done** for `new`, `check`, `edit`, `run`.
- `geom/` — primitive mesh generation, transforms. Planned.
- `ui/` — window, viewport, panels, sliders, picking. Planned.

Key structures:

- `Document` — owns parameters, shapes, coordinate systems, submodel instances, the tombstone
  list and the model's attributes (a sorted map from name to text). Entities are held by
  UUID; names live in an index that tolerates duplicates so hand-edited files load.
- `Parameter` — id, name, expression text (identity form), cached value.
- `Shape` — id, name, type, coordinate system id, dimension and position expressions,
  color, opacity, attributes (a sorted map from name to text).
- `CoordinateSystem` — id, name, parent, shift and rotate expressions.
- `Submodel` — id, name, path (as stored, with `/`), coordinate system id, and the overrides
  and hides of the container (D53, D55). It holds no geometry and does not read its file. An
  override is a target `Reference` (identities, then a parameter id or a shape id and a
  field name), a label and an expression; a hide is a target and a label. Built in PR 71.
- `ModelEvaluator` — builds one dependency graph per top-level model and evaluates in
  topological order, committing only if everything succeeds. It does no file access: nested
  reads (`leg.height`, `a.b.width`) ask a `ChildSource` for the child document, which the
  session supplies (`FileChildSource`, relative to the folder of the model file). Each
  instance chain gets its own copies of the child's nodes, so the same file included twice
  is independent, and include cycles are caught. **Planned (D54, D55):** expand over every
  instance and every override path so that override expressions can replace child values,
  and give instance-scoped lookups.
- `cmd::Command` — one parsed text command (a variant with one struct per command).
  `cmd::Session` executes it and returns an `Outcome` (`ok`, `message`, `quit`,
  `confirmation_needed`). It also keeps `base_directory()`, the folder of the model file,
  made absolute once when the session is created, and `unresolved_submodels()`; the `sub`
  command lives in `session_submodels.cpp`. **Planned (D56):** the session becomes a
  workspace of open models, so that `set` can edit a nested model.
- `core::Reference` (D52) — a list of segments, each a name or a UUID, with the head resolved
  in the model that holds the expression. It replaces the string-typed `QualifiedName`, and
  is also the type of an override or hide target (D55).

Separation of concerns: a **serializable document** (JSON-shaped) and an **evaluated
scene** (numeric geometry). Undo restores document snapshots; the scene is rebuilt or
patched from the document.

---

## 6. Override conflicts — resolved

The rule "only pure-number values may be overridden" removes most conflicts. The
remaining cases are decided:

1. **Multi-level override — permitted (D55).** A model may override parameters and
   dimensions of children, grandchildren and deeper descendants. When several models
   override the same value, the **outermost** wins; the inner override stays stored and is
   shadowed. Purity is judged on the expression in the file that defines the target, not on
   an override in between. Reading through nested submodels is allowed too (D52).
2. **Cross-model cycles — possible, and reported.** An override is an expression written in
   the container, so a child's value can depend on its container's values (D53, D54). Cycles
   across models are found on the expanded dependency graph and reported with the path
   across instances. Nothing is applied when one is found (D34).
3. **Stale overrides — kept, not applied, flagged.** If the target is edited so the
   override is no longer a pure number, or if the target, a shape or an instance on the way
   is deleted outright, or the field no longer exists, the override is marked stale and the
   user is prompted. It stays in the file; the child's own value is used until the user fixes
   it with `set!` or `unset!`. Never silently dropped or applied. An override on an
   unresolved submodel is kept as well (D51).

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
- Nested references (`a.b.c`) can be read (D52, [#20](https://github.com/en-em/UltraSimple/issues/20),
  built in PR 65):
  - Each segment after the head is resolved in the scope the previous one names: a submodel
    names its child model, a shape names its fields, a parameter ends the path.
  - Readable: a child's parameters (`leg.height`) and its shapes' dimensions
    (`leg.foot.width`), to any depth (`a.b.height`). The value is the one after the
    instance's overrides (D54); overrides are not evaluated yet, so today it is the child's
    own value.
  - Identity form: `@<submodel>.@<parameter>`, `@<submodel>.@<shape>.width`,
    `@<a>.@<b>.@<parameter>`. Users type and see names, and error messages never show ids;
    the translation uses the loaded child. A reference keeps the old name as a fallback label
    when the child is unavailable.
  - Child files are loaded when an expression needs them, relative to the folder of the
    file that holds the submodel. The same file included twice gives independent instances.
  - Errors: through an unresolved submodel — `submodel 'leg' is unresolved (file not found),
    so 'leg.height' cannot be used`; an ambiguous name in the child names the child file; a
    name deleted in the child reports its old name from the child's tombstones.
  - Not defined: fields such as `leg.foot.x` or `leg.foot.dimensions.x`; a box has `width`,
    `height` and `depth` (§7.2).
  - The string-typed qualified name is replaced by the structured `Reference` type.
- Whatever a reference can name, an override can replace and a hide can hide (D55); the same
  field names of §7.2 end an override target.

### 7.2 Shape fields (usable after `shape.`)

| Shape | Fields (in dimension order) |
|-------|-----------------------------|
| box | `width`, `height`, `depth` |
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
  "attributes": {"title": "Kitchen table", "version": "1.2"},
  "coordinate_systems": [
    {"id": "00000000000000000000000000000001", "name": "origin", "parent": null,
     "shift": ["0", "0", "0"], "rotate": ["0", "0", "0"]}
  ],
  "parameters": [
    {"id": "00000000000000000000000000000002", "name": "w", "expr": "2.5"}
  ],
  "shapes": [
    {"id": "00000000000000000000000000000003", "name": "C1", "type": "box",
     "coordinate_system": "00000000000000000000000000000001",
     "dimensions": ["@00000000000000000000000000000002",
                    "@00000000000000000000000000000002 * 2", "3"],
     "position": ["0", "0", "0"], "color": "#cccccc", "opacity": 1.0,
     "attributes": {"part": "base", "mass": "12.5"}}
  ],
  "submodels": [
    {"id": "00000000000000000000000000000004", "name": "leg", "path": "parts/leg.usm",
     "coordinate_system": "00000000000000000000000000000001",
     "overrides": [], "hidden": []}
  ],
  "tombstones": [
    {"id": "00000000000000000000000000000009", "name": "old_w", "kind": "parameter"}
  ]
}
```

(Real ids are random UUIDv4 values.) The `overrides` and `hidden` lists of a submodel are
described in §8.3; they are empty in this example.

### 8.1 Rules

- Every cross-reference between entities is a UUID; names are labels only.
- Expressions are saved in identity form (D27). A name that is unknown or ambiguous at save
  time is saved as written, and the file still loads.
- The five entity arrays (`coordinate_systems`, `parameters`, `shapes`, `submodels`,
  `tombstones`) and the model's `attributes` object may be absent and then count as empty.
  Optional shape fields (`position`, `color`, `opacity`, `attributes`) have defaults. Saving
  always writes all of them, so a model without submodels has `"submodels": []`.
- Attribute values, in the model and in shapes, are JSON strings (D47). A JSON number found
  in a file is converted to text and the file loads with a warning; booleans, null, arrays
  and objects are a load error with the path, for example `attributes.x` or
  `shapes[0].attributes.x`.
- A submodel entry has the required fields `id`, `name`, `path` and `coordinate_system`, and
  the optional lists `overrides` and `hidden` (§8.3). The `path` is kept exactly as stored:
  relative to the folder of the file that holds the entry, with `/` separators (D50). Loading
  checks the child file only to report whether it can be used (D51) and whether the
  overrides and hides still fit it (D53, D55); nothing from the child is stored in the
  container.
- A deleted submodel leaves a tombstone of kind `submodel`, so its id and name are kept like
  those of any other entity (D23, D29). Its overrides and hides go with it.
- Coordinate systems may appear in any order.
- Unknown fields are ignored and not preserved (D31).
- Cached evaluation results are never saved.

### 8.2 Load policy (D32)

| Problem | Result |
|---------|--------|
| Invalid JSON, missing or mistyped field (for a submodel, for example `submodels[0].path`), malformed UUID, unknown shape type or entity kind, newer `format_version`, an attribute value that is not text or a number | Load fails; the error carries the path in the file |
| A missing field or an invalid target in an override or hide, for example `submodels[0].overrides[1].expr` or `submodels[0].hidden[0].target` | Load fails; the error carries the path |
| Duplicate id, empty name, dangling coordinate system or parent, parent cycle, tombstone clashing with a live entity | That entity is skipped with a warning |
| A submodel entry with a duplicate id, an empty name, an empty path or a coordinate system that does not exist | That entry is skipped with a warning |
| A submodel whose file is missing, unreadable, invalid, does not evaluate or would include itself (D51) | Loads; the instance is kept as unresolved and saved unchanged, with a warning such as `submodel 'leg': leg.usm: file not found`; its overrides and hides are kept and a second warning says so |
| An override or hide that no longer fits the files below it (§8.3) | Loads; kept, not applied, with a warning |
| The same target overridden twice, or a shape hidden twice | Loads; the first is kept, with a warning |
| Duplicate names | Loads; warning asks the user to rename one entity |
| Wrong dimension or position count | Loads; warning |
| A number as an attribute value (model or shape) | Loads; converted to text, with a warning per attribute |

A skipped entity is lost if the file is saved over. `edit` and `run` print the warnings and
say so. An unresolved submodel is not skipped: it is kept, and saving does not change it.

**TODO (design):** schema migration policy for future format versions.

### 8.3 Overrides and hides in the file (D53, D55)

Built in PR 71 (storage and load warnings). Evaluation is #68 and the commands are #69.
Each `submodels` entry may carry two more lists, absent meaning empty and always written:

```json
{"id": "...04", "name": "leg", "path": "leg.usm", "coordinate_system": "...01",
 "overrides": [
   {"target": "@<foot instance uuid>.@<child parameter uuid>", "name": "foot.height",
    "expr": "@<container parameter uuid> / 2"},
   {"target": "@<plate shape uuid>.width", "name": "plate.width", "expr": "2"}],
 "hidden": [{"target": "@<foot instance uuid>.@<foot shape uuid>", "name": "foot.toe"}]}
```

- `target` is a path of identities that starts inside the instance the entry belongs to: the
  ids of the instances to pass through, then the id of the entity. The forms are
  `@<parameter>` (a parameter of the child), `@<instance>.@<instance>.@<parameter>` (a
  parameter of a grandchild), `@<shape>.width` (a dimension of a shape; the field name after
  the last id is text, §7.2) and, for a hide, an id path that ends in a shape id. Every id is
  the id inside the file of the model that holds the entity, so a rename there changes
  nothing here.
- `name` is only a label for messages and for a child that is unavailable, for example
  `foot.height`.
- `expr` is an expression in the container's scope, in identity form (D27, D52); it may use
  `@<submodel>.@<parameter>` references to children.
- A target that is not a path of that shape (a name where an id is expected, a field name on
  a hide, an empty path) is a load error with the path, as is a missing field, for example
  `submodels[0].overrides[1].expr`. A target overridden twice, or a shape hidden twice,
  loads with a warning and the first is kept.
- An override or hide is **stale** when its target no longer fits (D53, D55): an instance on
  the way or the parameter or shape was deleted, the field no longer exists, or the
  parameter or dimension is no longer a pure number in the file that defines it (D5). It
  loads, it is kept, and it is reported with a warning such as
  `submodel 'mid': override 'inner.k' is stale: parameter deleted in inner.usm (kept, not
  applied)`. Entries of an unresolved submodel are kept and reported, but not called stale.

---

## 9. Editing

### 9.0 Undo/redo (D43)

- Before every command that changes the model, `Session` takes a snapshot of the document
  (`io::snapshot`). Undo restores the previous snapshot (`io::build_document`) and keeps the
  current one for redo; a new edit clears the redo stack.
- A command is all-or-nothing: if it fails, or the model no longer evaluates afterwards, the
  snapshot is restored and nothing is recorded.
- Per-document stacks; cleared when the document closes; no depth limit.
- `dirty()` compares the current state with the last loaded or saved snapshot, so undoing
  back to the saved state counts as clean.
- `use` only moves the working coordinate system; it is not undoable.
- **Planned (D56):** a `set` that edits a nested model records the snapshots of every model
  it changed in one history entry, and `undo` restores them all.

### 9.1 Text command language

One command per line. Blank lines and lines starting with `//` are ignored. Names are plain
identifiers (letters, digits, `_`, not starting with a digit). Vectors are written
`(a, b, c)` and each part is an expression.

| Command | Meaning |
|---------|---------|
| `param [name] = expr` | New parameter. The `=` is always required |
| `box [name] [size=(w,h,d)] [position=(x,y,z)] [in=cs] [color=#rrggbb] [opacity=0..1]` | New box; default size `(1,1,1)`, position zero, placed in the working coordinate system |
| `cs [name] [parent=cs] [identity \| shift=(x,y,z) rotate=(rx,ry,rz)]` | New coordinate system; the parent defaults to the working one |
| `sub name [path] [in=cs]` | Add a submodel (D50, section 9.3). The path defaults to `name.usm` and is relative to the folder of the model file |
| `set name = expr` | Change a parameter |
| `set name.field = expr` | Change `width`, `height`, `depth`, `color` or `opacity` of a box |
| `set name.field = (a, b, c)` | Change `size` or `position` of a box, `shift` or `rotate` of a coordinate system |
| `set sub.name = expr`, `set sub.sub.name.field = expr` | **Planned (D56).** Change a value inside a submodel, at any depth. The command edits the model that holds it, and names in the value are resolved in that model; see section 9.4 |
| `set! sub.name = expr`, `set! sub.shape.field = expr` | **Planned (D53, D55).** Override a parameter or a dimension of a child, at any depth, with an expression of this model; see section 9.4 |
| `unset! sub.name`, `unset! sub.shape.field` | **Planned (D53, D55).** Remove the override |
| `hide sub.shape`, `show sub.shape` | **Planned (D53, D55).** Hide or show a shape of a child, at any depth |
| `attr key = value` | Set a text attribute of the model, replacing any value the key already had (D49) |
| `attr shape.key = value` | Set a text attribute of a shape; the shape is the part before the first dot |
| `unattr key`, `unattr shape.key` | Remove an attribute; it is an error if there is no such key |
| `rename old new` | Rename any entity; expressions keep working |
| `delete name [force]` | Delete with dependents (D44) |
| `move shape to cs` | Place a shape in another coordinate system (D45) |
| `use cs` | Set the working coordinate system for new boxes and systems |
| `list` | Show coordinate systems, parameters (with values), shapes with their attributes, submodels, and the model's attributes |
| `undo`, `redo` | Step through the history |
| `save` | Write the model file |
| `quit` | Leave; `edit` warns once if there are unsaved changes |
| `help` | Show the command summary |

Automatic names: when a name is omitted the new entity is called `<prefix><n>` with the
lowest `n` that is free (`box1`, `CS1`, `param1`). New names must not clash with any existing
name.

Attribute values: `attr title = two words` stores `two words`; `attr b.note = "  padded  "`
stores the spaces; `attr q = "say \"hi\""` stores `say "hi"`; `attr b.empty = ""` stores
an empty value. A `//` inside a value is kept, because only a whole line starting with `//` is
a comment. The old form `attr b mass = 5` is rejected with a hint to write `attr b.mass = 5`.

### 9.2 Config file (D41)

JSON, for example `{"name_prefixes": {"box": "Block", "cs": "frame", "param": "p"}}`.
Location: `%APPDATA%/UltraSimple/config.json` (Windows), `~/Library/Application
Support/UltraSimple/config.json` (macOS), otherwise `$XDG_CONFIG_HOME` or `~/.config`, then
`ultrasimple/config.json`. `--config <file>` replaces it and must exist. An invalid prefix, a
value that is not a string, or an unknown key is ignored with a warning.

### 9.3 Submodels: `sub` (D50 and D51)

```
sub <name> [<path>] [in=<cs>]
```

- **name** — required; a plain identifier, unique among all entities. It is the handle for the
  override, hide and reference syntax (`name.param`).
- **path** — optional. If omitted it is `<name>.usm` (`sub leg` means `leg.usm`). A given path is
  used as written; no suffix is added. It may be quoted like an attribute value, so
  `sub leg "parts/oak leg.usm"` works.
- **in=cs** — optional; defaults to the working coordinate system. The instance sits at that
  system's origin. To offset or rotate it, create a coordinate system and place the submodel
  there.

Path rules:

- A relative path is relative to the folder of the container's `.usm` file, never to the
  current working directory. The session makes that folder absolute once, when it is created
  (`Session::base_directory()`). The shell's tab-completion works from the working directory
  and can differ from the container's folder.
- The path is stored as written, with `\` turned into `/`.
- Absolute paths, drive letters and empty paths are errors. `..` is allowed.
- A session without a file (a model that was never given a path) cannot add submodels.

What `sub` checks. It fails and changes nothing if the file is missing or is not a valid model,
if the child does not evaluate on its own, if the child would include the container directly or
through other submodels, or if the name is taken. The message shows the chain, for example
`a.usm -> b.usm -> a.usm`. Cycles are found by **file identity** (`std::filesystem::equivalent`),
not by path text, so differently cased paths, symbolic links and `..` cannot hide one; for a
file that does not exist yet the normalised path text is compared. The chain is followed to a
depth of 32; a deeper chain is refused with a message that says so. Including the same file twice,
or through two children, is not a cycle. A file further down the chain that cannot be read ends
that branch and is not a problem of this submodel.

What is stored. The file has an optional top-level `submodels` array, always written; the
format stays version 1 (D38). Each entry has `id`, `name`, `path` (as written) and
`coordinate_system`, and the `overrides` and `hidden` lists of §8.3 (built in PR 71; their
commands are planned). Tombstones have the kind `submodel`. Undo restores the instance record.
The child's geometry is regenerated and never saved (D14). Deleting a coordinate system also
deletes the submodels placed in it (D44), and `rename` works as for other entities.

Unresolved instances (D51). Loading checks every child file. A submodel whose file is missing
(`file not found`), unreadable, invalid (`not a valid model file: ...`), does not evaluate
(`does not evaluate: ...`) or would include itself (`it would include itself: a.usm -> b.usm ->
a.usm`) stays in the container, is saved unchanged, and produces a load warning such as
`submodel 'leg': leg.usm: file not found`. `list` shows `leg (submodel, unresolved: file not
found) -> leg.usm in up`, and `leg (submodel) -> leg.usm in up` for a usable one, under a
`Submodels:` heading. The status is read from the files each time, so it follows the disk. A
new expression that refers to an unresolved submodel is refused with `submodel 'leg' is
unresolved (...), so it cannot be used in an expression`. It resolves again through the reload
prompt (D15, [#24](https://github.com/en-em/UltraSimple/issues/24)).

Tracking: [#17](https://github.com/en-em/UltraSimple/issues/17),
[#18](https://github.com/en-em/UltraSimple/issues/18),
[#19](https://github.com/en-em/UltraSimple/issues/19) and
[#26](https://github.com/en-em/UltraSimple/issues/26) are built.

### 9.4 Overrides, hides and `set` inside a submodel (D52 to D56) — Planned

The storage is built (§8.3, PR 71); evaluation is [#68](https://github.com/en-em/UltraSimple/issues/68)
and the commands are [#69](https://github.com/en-em/UltraSimple/issues/69).

```
set! leg.height = table_height / 2            override a parameter of submodel leg
set! leg.foot.width = 0.3                     override a dimension of a shape of leg
set! foo.bar.baz.box1.height = param1         override at any depth
unset! leg.height                             remove the override
hide leg.foot                                 hide a shape of leg
hide foo.bar.baz.box1                         hide at any depth
show leg.foot                                 show it again
```

- The path starts with a submodel of this model and passes through submodels; the last name
  is a parameter or a shape field (`set!`, `unset!`) or a shape (`hide`, `show`). It can be
  anything that §7.1 lets an expression read.
- The value of `set!` is an expression in the container's scope. It may use the container's
  parameters and values read from children (`leg.width`, `other.height`, `a.b.height`).
- The target must be a pure number in the file that defines it (D5). Overriding one that is
  an expression, one that does not exist or a field the shape does not have is an error.
- When a model in between overrides the same value, the outermost override wins; the inner
  one stays stored (D55).
- The override replaces the expression in that chain of instances only. If the child has
  `height = width` and the container sets `child.width = 42`, then `height` is 42 in that
  instance. If the container sets `child.width = child.height`, that is a cycle and the
  command fails with the path (D54).
- `list` shows, under the instance, one line per override and one for hides:
  `height = table_height / 2  (leg.usm: 0.9)`, `hidden: foot`. A stale override is marked:
  `height = 0.7  [stale: parameter deleted in leg.usm]`. Deep targets show the path of
  names, for example `foot.width = 0.3`.
- Undo and redo cover all four commands, `rename` of a submodel changes nothing stored, and
  deleting the submodel deletes its overrides and hides.

**`set` inside a submodel (D56).** `set` with a path that passes through a submodel edits the
model at the end of the path, as if it were open in a window of its own:

| | `set foo.bar.baz.box1.height = X` | `set! foo.bar.baz.box1.height = X` |
|---|---|---|
| Names in `X` are resolved in | `baz`, the model that holds `box1` | this model |
| What changes | the file of `baz`, so every instance of it | this model's override for this chain of instances |
| The target must be | anything that can be set in `baz` | a pure number in `baz.usm` (D5) |
| Undo restores | `baz` (and the models changed with it) | this model |

- `set foo.bar.baz.box1.height = 42` is fine. `set foo.bar.baz.box1.height = param1` fails
  unless `baz` has a name `param1`; the message says so and suggests `set!`, which evaluates
  its value here.
- The message of a successful `set` names the file that changed and how many instances of it
  this model has.
- The edited model and this model must both still evaluate afterwards; otherwise nothing
  changes. Overrides elsewhere that target the edited value become stale if it stops being a
  pure number, as in §8.3.
- The session keeps the edited model in memory until `save`, which writes every changed model;
  containers see the unsaved edit. `rename`, `delete`, `move` and `attr` will accept the same
  paths later; a command that names things in two models is an error.
- The workspace and `set` inside a submodel are tracked in
  [#74](https://github.com/en-em/UltraSimple/issues/74); separate windows for several models
  are future work ([#72](https://github.com/en-em/UltraSimple/issues/72)).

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
- Libraries: `ultrasimple_expr`, `ultrasimple_core`, `ultrasimple_io`, `ultrasimple_cmd`
  (parser, attribute syntax, names and submodel paths, no model dependency),
  `ultrasimple_session` (session, config, appearance, submodel checks) and `ultrasimple_app`;
  the `ultrasimple` executable and `ultrasimple_tests` link `ultrasimple_app`.

### 11.1 Command line

```
ultrasimple [--config <file>] <command>

ultrasimple new <file.usm>             create an empty model (never overwrites)
ultrasimple check <file.usm>           load, evaluate, print parameters and shape dimensions
ultrasimple edit <file.usm>            edit interactively (commands of section 9.1)
ultrasimple run <file.usm> <script>    apply a script; stops at the first error
ultrasimple version | help
```

Exit status: 0 ok, 1 usage or file error, 2 invalid model file, 3 model does not evaluate,
4 a script command failed. `edit` and `run` refuse a model file that does not exist; `new`
creates it.

---

## 12. Milestones

The roadmap is tracked as GitHub milestones: [7: Submodels](https://github.com/en-em/UltraSimple/milestone/1),
[8: Geometry generation](https://github.com/en-em/UltraSimple/milestone/2),
[9: Graphics](https://github.com/en-em/UltraSimple/milestone/3) and
[10: Polish](https://github.com/en-em/UltraSimple/milestone/4). The table keeps the history
and the short state of each one.

| # | Milestone | State |
|---|-----------|-------|
| 1 | Expression engine, dependency graph, cycle detection | Done (PR 1) |
| 2 | Document model with UUID identity, tombstones, name resolution | Done (PR 2) |
| 3 | Model evaluator, qualified names | Done (PR 3) |
| 4 | JSON persistence, `@uuid` references | Done (PR 4) |
| 5 | Identity form on save, command-line tool, PROJECT.md refresh | Done (PR 5) |
| 6 | **Text commands** to add and manipulate geometry, with undo/redo | Done (box and transforms: PR 6; parser and names: PR 7; session, undo, config: PR 11; `edit`, `run`, docs: PR 12) |
| 6a | Text attributes on the model and its shapes: storage, `attr`, `unattr`, `list` (D47–D49) | Done (PR 13) |
| 7 | Submodels: references, overrides, hides, reload prompt | In progress; tracking issue [#16](https://github.com/en-em/UltraSimple/issues/16). Done: the `sub` command and file storage (PR 29), unresolved instances and include cycles by file identity (PR 31), nested reads through submodels (PR 65, [#20](https://github.com/en-em/UltraSimple/issues/20)), storage of overrides and hides at any depth with the stale check on load (PR 71, [#67](https://github.com/en-em/UltraSimple/issues/67)). Designed (D53–D56): evaluation over every instance ([#68](https://github.com/en-em/UltraSimple/issues/68)), the commands ([#69](https://github.com/en-em/UltraSimple/issues/69)), `set` inside a submodel ([#74](https://github.com/en-em/UltraSimple/issues/74)). Open: attributes on submodels, changing a path, the reload prompt |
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

- Milestones 1–6 and 6a are complete. Milestone 7 is in progress: submodels can be added with
  `sub`, are stored in the file, listed, deleted with their coordinate system, checked at
  load (unresolved ones are kept and reported), and survive undo, redo, save and load
  (PR 29, PR 31). Expressions can read parameters and box dimensions through submodels to
  any depth (PR 65). The MIT license is in place (PR 15).
- A model can be created, edited with text commands (boxes, coordinate systems, parameters,
  color, opacity, text attributes and submodels), undone, saved, loaded and evaluated from the
  command line.
- Designed on 14 Dec 2026: nested references (D52, built in PR 65), override and hide
  commands (D53) and evaluation over an expanded graph (D54, built only as far as nested
  reads need). D30 was redone because cycles can span models.
- Designed on 22 Dec 2026: overrides and hides at any depth and on shape dimensions, with the
  outermost override winning (D55, which supersedes D17), and `set` on a name inside a
  submodel resolved in the model it leads to, with a workspace of open models (D56). Built in
  PR 71: the storage of overrides and hides as paths of ids, with load warnings for stale
  entries found through the chain of child files.
- Next, in milestone 7 ([#16](https://github.com/en-em/UltraSimple/issues/16)): the expanded
  graph over every instance and every override path with cross-model cycle messages
  ([#68](https://github.com/en-em/UltraSimple/issues/68)), then the `set!`, `unset!`,
  `hide` and `show` commands ([#69](https://github.com/en-em/UltraSimple/issues/69)); `set`
  inside a submodel needs the workspace of D56
  ([#74](https://github.com/en-em/UltraSimple/issues/74)). Attributes on
  submodels, changing a path and the reload prompt still need design.

---

## 15. TODO (user)

- [X] Decide override conflict handling (§6, cases 1–3).
- [X] Confirm GUI toolkit (§10) — Dear ImGui + GLFW.
- [X] Confirm CI / dependency management (§11) — GitHub Actions + vcpkg.
- [X] Additional primitives / attributes — GUID scheme adopted.
- [X] Preferred application name — UltraSimple.
- [X] Decide whether GUIDs are UUIDv4 or short random strings — UUIDv4 (D25).
- [X] Decide whether attribute values are text or may be numbers too — text only (D47).
- [X] Decide the `sub` syntax, path base and unresolved children — D50, D51.
- [X] Confirm license — MIT, with a note on AI-generated material (README, PR 15).
- [X] Decide nested references, override and hide syntax and evaluation across models —
  D52, D53, D54.
- [X] Decide overrides at any depth, dimension overrides and `set` inside a submodel — D55,
  D56 (D5 kept).

---

## 16. Open design questions (TODO design)

Resolved for milestone 6 (see D38–D46): command grammar, coordinate-system transforms,
naming and the working coordinate system. Resolved for milestone 6a (D47–D49): the
attribute value type, the attribute commands and attributes on the model. Resolved for
milestone 7 so far: the `sub` command, the path base and unresolved children (D50, D51),
nested references (D52), override and hide commands (D53), evaluation across instances
(D54), overrides at any depth and on dimensions (D55) and `set` inside a submodel (D56).

Still open. Items for milestone 7 are GitHub issues under
[#16](https://github.com/en-em/UltraSimple/issues/16); discuss and settle them there, then record
the decision in §4.

1. **Truncated pyramid.** Its five dimensions have no field names yet.
2. ~~**Qualified identifiers.**~~ Resolved by D52 ([#20](https://github.com/en-em/UltraSimple/issues/20))
   and built for reads (PR 65).
3. **Other primitives.** Only `box` can be created from text commands.
4. **Grammar document.** An EBNF for expressions and commands, and a fixed error message
   format (§7.2 TODO).
5. **Attributes on submodels.** Same commands as for shapes; decide how a container shows and
   overrides the attributes of a contained model.
   [#23](https://github.com/en-em/UltraSimple/issues/23)
6. ~~**Override and hide commands.**~~ Resolved by D53 and D55
   ([#21](https://github.com/en-em/UltraSimple/issues/21)); storage built in PR 71, the
   implementation is open ([#68](https://github.com/en-em/UltraSimple/issues/68),
   [#69](https://github.com/en-em/UltraSimple/issues/69)).
7. **Removing and replacing submodels.** `delete` already covers removal with dependents (D44);
   decide whether a command can change the path of an existing instance.
   [#27](https://github.com/en-em/UltraSimple/issues/27)
8. **Reload prompt.** How `edit` and `run` detect and resolve a changed or unresolved child
   (D15, D19, D51). [#24](https://github.com/en-em/UltraSimple/issues/24)
9. ~~**Workspace of open models and `set` inside a submodel (D56).**~~ The rule is decided
   (D56); the implementation (a session that holds several documents, one history, `save` of
   all changed models, the evaluator and scene served from memory) is
   [#74](https://github.com/en-em/UltraSimple/issues/74), and separate windows are
   [#72](https://github.com/en-em/UltraSimple/issues/72).

Items 1, 3 and 4 have no issue yet; they are not part of milestone 7.

---

## 17. Known limitations

- A model that already fails to evaluate (for example a hand-edited file) rejects every
  edit, because each edit re-evaluates the whole model.
- Dependents of a deleted entity are found by searching stored expressions for its
  `@<uuid>` reference.
- Color and opacity are validated both in the command parser and in `cmd/appearance`; the
  parser should call the shared helpers.
- `Document::resolve_qualified` is a leftover and will be removed.
- Entities skipped on load are lost if the file is saved over (`edit` and `run` warn).
- The atomic save falls back to remove-then-rename where the platform will not rename over
  an existing file.
- `edit` has no line editing or history; it reads plain lines.
- A number converted to an attribute value keeps the JSON library's text form, so `1e3` in a
  file becomes `1000.0`.
- Only the model and its shapes carry attributes; coordinate systems, parameters and submodels
  do not.
- A model attribute whose name contains a dot, which only a hand-edited file can hold, loads
  but cannot be edited with `attr` or `unattr`, because `a.b` names attribute `b` of shape
  `a`.
- `json_format.cpp` is the only code that touches nlohmann-json for model files; the config
  reader in `cmd/config.cpp` also uses it.
- Submodels can be read from in expressions (PR 65), and overrides and hides are stored and
  checked for staleness on load (PR 71), but they are not evaluated and no command sets them
  yet (D53 to D55 are designed; #68 and #69).
- The evaluator keeps its own copy of the table of shape field names; `core/dimension_fields.hpp`
  holds the shared one, and #68 switches the evaluator over.
- `set` on a name inside a submodel (D56, [#74](https://github.com/en-em/UltraSimple/issues/74))
  is not built: it needs the workspace of open models, and only the current model can be
  edited today.
- Child files are re-read on every `list` and on every edit that adds an expression referring
  to a submodel; there is no cache.
- `list` can still show an identity for a hand-edited reference to an entity that was deleted
  in a child.
- A cycle through the container file itself is found by file identity only when that file
  exists on disk; for a model that was never saved, a differently cased spelling of its own
  name is not recognised.
