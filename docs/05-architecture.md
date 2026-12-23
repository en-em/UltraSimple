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
  is independent, and include cycles are caught. The graph is expanded over every loadable
  instance, to any depth, and applies the overrides (D54, D55, PR 76): an override replaces
  the expression of its target in that chain's copy, is read in the scope of the model that
  holds it, and the outermost one wins. Stale overrides and entries on or below an unresolved
  instance are ignored, and hides do not change evaluation. `parameter_value(chain, id)` and
  `dimension_value(chain, shape, index)` give the value inside an instance chain, for the
  scene.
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
