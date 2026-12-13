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
- Cycles in the dependency graph must be detected and reported as errors.

### 3.4 Parametric evaluation

- Dimensions, transform components, etc. are stored symbolically, not as numbers.
- Numeric evaluation happens when needed: on model load and on each parameter change.
- On a numeric error (division by zero, domain error, negative radius), report the error
  and revert the change.
- Only affected nodes are re-evaluated (topological order over the dependency DAG).

### 3.5 Hierarchy and submodels

- A model may include another model as a subobject **by reference** (relative path). The
  path is relative to the folder of the container's file, never to the current working
  directory (D50).
- The container holds a copy of the submodel's **regenerated geometry**, not its full
  symbolic model. The copy may differ from the original because of parameter overrides.
- The container may override parameters of the contained model and selectively hide shapes.
- Overrides and hides affect only the copy inside the container, never the file on disk.
- Only parameters whose expressions are **pure numbers** may be overridden.
- Parameters that have dependents may still be overridden; dependents re-evaluate.
- **Overrides apply only to immediate children.** A model may not override parameters of
  a grandchild or deeper descendant.
- A submodel may refer to its own children but never to its parent (see D30).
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
| D5 | Only pure-number parameters overridable | Avoids most override conflicts |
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
| D36 | The `ultrasimple` executable is a command-line tool (`new`, `check`, `edit`, `run`, `version`, `help`) | Headless verification before any UI |
| D37 | In memory, expressions are held in identity form; the command layer converts names to identity form on input and back to names for display (`to_identity_form`, `to_display_form`) | Implements D26 |
| D38 | The primitive `cuboid` is renamed `box`; the file value is `"box"`. File format version stays 1 and is changed in place until the first deployment; files with `"cuboid"` or the old `transform` field no longer load | Shorter name; no users yet, so no migration |
| D39 | A coordinate system stores `shift` and `rotate`, three expressions each, default zero. Rotation order is X, then Y, then Z, in degrees, applied after the shift. `identity` means all zeros and cannot be combined with `shift` or `rotate` | Replaces the opaque `transform` string |
| D40 | Text command language of §9.1: `param`, `box`, `cs`, `set`, `rename`, `delete`, `move`, `use`, `list`, `undo`, `redo`, `save`, `quit`, `help` (`attr` and `unattr` were added by D48 and D49, `sub` by D50). Names are optional on creation; `param` always needs `=`; blank lines and lines starting with `//` are ignored | Resolves §16 items 1, 3 and 4 |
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
| D51 | A submodel whose file is missing, unreadable, invalid or cyclic is kept as **unresolved**: it stays in the container with its name, path and coordinate system, it is saved unchanged, and loading prints a warning that names the path and the reason. It contributes no geometry and cannot be overridden or referred to until it resolves. The `sub` command itself still fails if the file cannot be loaded and evaluated. The reload prompt (D15) is the way to resolve it. Decided 10 Dec 2026; refines D32 for submodels. Storage is built (PR 29); the unresolved state and the load warning are not yet (§9.3) | Saving a container must never lose an instance because a file was moved |

---

## 5. Architecture

Modules (as built, with the main types):

- `expr/` — lexer, parser, AST, evaluator. **Done.**
- `core/` — `Document` (entities, name index, tombstones, restore API, model attributes),
  `Parameter`, `Shape`, `CoordinateSystem`, `Submodel`, `Uuid`, `DependencyGraph`,
  `ModelEvaluator`, `QualifiedName`, expression-text rewriting. **Done** for the current scope.
- `io/` — plain-data file mirror (`FileData`), `snapshot()` / `build_document()`,
  atomic file writing, JSON (nlohmann-json). **Done** for format version 1.
- `cmd/` — command parser (`parse_line`), the attribute syntax (`attribute_text`), submodel
  path rules (`submodel_path`), automatic names, config loading, appearance helpers (color,
  opacity) and `Session`, which applies commands to a `Document` with undo/redo. **Done** for
  boxes, coordinate systems, parameters, attributes and adding submodels.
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
- `Submodel` — id, name, path (as stored, with `/`), coordinate system id. It holds no
  geometry and does not read its file.
- `ModelEvaluator` — builds one dependency graph per model, evaluates in topological order,
  commits only if everything succeeds.
- `cmd::Command` — one parsed text command (a variant with one struct per command).
  `cmd::Session` executes it and returns an `Outcome` (`ok`, `message`, `quit`,
  `confirmation_needed`). It also keeps `base_directory()`, the folder of the model file,
  made absolute once when the session is created; the `sub` command lives in
  `session_submodels.cpp`.

Separation of concerns: a **serializable document** (JSON-shaped) and an **evaluated
scene** (numeric geometry). Undo restores document snapshots; the scene is rebuilt or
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
- Nested references (`a.b.c`) are not supported yet; they arrive with submodels
  ([#20](https://github.com/en-em/UltraSimple/issues/20)).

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
     "coordinate_system": "00000000000000000000000000000001"}
  ],
  "tombstones": [
    {"id": "00000000000000000000000000000009", "name": "old_w", "kind": "parameter"}
  ]
}
```

(Real ids are random UUIDv4 values.) The `overrides` and `hidden` lists of a submodel are not
part of the file yet; they arrive with their commands (§9.3).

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
- A submodel entry has the required fields `id`, `name`, `path` and `coordinate_system`. The
  `path` is kept exactly as stored: relative to the folder of the file that holds the entry,
  with `/` separators (D50). Loading does not read the child file.
- A deleted submodel leaves a tombstone of kind `submodel`, so its id and name are kept like
  those of any other entity (D23, D29).
- Coordinate systems may appear in any order.
- Unknown fields are ignored and not preserved (D31).
- Cached evaluation results are never saved.

### 8.2 Load policy (D32)

| Problem | Result |
|---------|--------|
| Invalid JSON, missing or mistyped field (for a submodel, for example `submodels[0].path`), malformed UUID, unknown shape type or entity kind, newer `format_version`, an attribute value that is not text or a number | Load fails; the error carries the path in the file |
| Duplicate id, empty name, dangling coordinate system or parent, parent cycle, tombstone clashing with a live entity | That entity is skipped with a warning |
| A submodel entry with a duplicate id, an empty name, an empty path or a coordinate system that does not exist | That entry is skipped with a warning |
| Duplicate names | Loads; warning asks the user to rename one entity |
| Wrong dimension or position count | Loads; warning |
| A number as an attribute value (model or shape) | Loads; converted to text, with a warning per attribute |

A skipped entity is lost if the file is saved over. `edit` and `run` print the warnings and
say so. (Submodels follow D51 instead for an unreadable child file: the instance is kept as
unresolved, not skipped. Loading does not do this yet; see §9.3.)

**TODO (design):** schema migration policy for future format versions.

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
  later override, hide and reference syntax (`name.param`).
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
through other submodels (detected by canonical file path along the chain, to a depth of 32;
a file further down the chain that cannot be read ends that branch and is not an error), or if
the name is taken.

What is stored. The file has an optional top-level `submodels` array, always written; the
format stays version 1 (D38). Each entry has `id`, `name`, `path` (as written) and
`coordinate_system`; the `overrides` and `hidden` lists arrive with their commands. Tombstones
have the kind `submodel`. Undo restores the instance record. The child's geometry is
regenerated and never saved (D14). `list` shows, for example,
`leg (submodel) -> leg.usm in CS1` under a `Submodels:` heading. Deleting a coordinate system
also deletes the submodels placed in it (D44), and `rename` works as for other entities.

Unresolved instances (D51). **Not built yet** ([#19](https://github.com/en-em/UltraSimple/issues/19)).
Today, loading does not read child files, so a missing child is not noticed until `sub` is used
again. The planned behaviour: a container with a missing or unreadable child loads with a
warning, keeps the instance and saves it unchanged. An unresolved instance has no geometry, and
it cannot be overridden or referred to; an expression that mentions it is an error that says
so. It resolves again through the reload prompt (D15). `list` would show
`leg (submodel, unresolved: file not found)`.

Tracking: [#17](https://github.com/en-em/UltraSimple/issues/17) (the command) and
[#18](https://github.com/en-em/UltraSimple/issues/18) (file storage) are built;
[#19](https://github.com/en-em/UltraSimple/issues/19) (unresolved instances) and
[#26](https://github.com/en-em/UltraSimple/issues/26) (include cycles found at load time) are
open.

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
  `ultrasimple_session` (session, config, appearance) and `ultrasimple_app`; the
  `ultrasimple` executable and `ultrasimple_tests` link `ultrasimple_app`.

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
| 7 | Submodels: references, overrides, hides, reload prompt | In progress; tracking issue [#16](https://github.com/en-em/UltraSimple/issues/16). Done: the `sub` command and file storage (PR 29, #17 and #18). Open: unresolved instances, include cycles at load time, overrides, hides, nested references, attributes, the reload prompt |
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

- Milestones 1–6 and 6a are complete. Milestone 7 has started: submodels can be added with
  `sub`, are stored in the file, listed, deleted with their coordinate system, and survive
  undo, redo, save and load (PR 29). The MIT license is in place (PR 15).
- A model can be created, edited with text commands (boxes, coordinate systems, parameters,
  color, opacity, text attributes and submodels), undone, saved, loaded and evaluated from the
  command line.
- Next, in milestone 7 ([#16](https://github.com/en-em/UltraSimple/issues/16)): unresolved
  submodels (#19) and include cycles at load time (#26), which are designed; then overrides,
  hides, nested references, attributes on submodels and the reload prompt, which still need
  design.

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

---

## 16. Open design questions (TODO design)

Resolved for milestone 6 (see D38–D46): command grammar, coordinate-system transforms,
naming and the working coordinate system. Resolved for milestone 6a (D47–D49): the
attribute value type, the attribute commands and attributes on the model. Resolved for
milestone 7 so far (D50, D51): the `sub` command, the path base and unresolved children.

Still open. Items for milestone 7 are GitHub issues under
[#16](https://github.com/en-em/UltraSimple/issues/16); discuss and settle them there, then record
the decision in §4.

1. **Truncated pyramid.** Its five dimensions have no field names yet.
2. **Qualified identifiers.** Eventually resolve only the head and pass the rest to the
   named shape or submodel, and use a structured type instead of a string.
   [#20](https://github.com/en-em/UltraSimple/issues/20)
3. **Other primitives.** Only `box` can be created from text commands.
4. **Grammar document.** An EBNF for expressions and commands, and a fixed error message
   format (§7.2 TODO).
5. **Attributes on submodels.** Same commands as for shapes; decide how a container shows and
   overrides the attributes of a contained model.
   [#23](https://github.com/en-em/UltraSimple/issues/23)
6. **Override and hide commands.** The syntax for overriding a child's parameters and hiding
   its shapes, and how `list` shows them.
   [#21](https://github.com/en-em/UltraSimple/issues/21)
7. **Removing and replacing submodels.** `delete` already covers removal with dependents (D44);
   decide whether a command can change the path of an existing instance.
   [#27](https://github.com/en-em/UltraSimple/issues/27)
8. **Reload prompt.** How `edit` and `run` detect and resolve a changed or unresolved child
   (D15, D19, D51). [#24](https://github.com/en-em/UltraSimple/issues/24)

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
- Submodels are stored and listed but contribute nothing yet: they are not evaluated, have no
  geometry and cannot be overridden or referenced. Loading does not read child files, so a
  missing child is not reported (#19), and an include loop is only caught when `sub` is used
  (#26).
- The loop check in `sub` compares canonical file paths, so on a case-insensitive file system
  two spellings of one file can slip through (#26).
