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
  opacity), `FileChildSource` (loads child files for the evaluator), `Workspace` (the open
  models, see below), the edit code shared by all models (`edit_support`) and `Session`,
  which applies commands to the models of a workspace with undo/redo. **Done** for boxes,
  coordinate systems, parameters, attributes, adding submodels, `set` inside a submodel and
  the override and hide commands `set!`, `unset!`, `hide` and `show` (PR 80).
- `app/` — command-line front end: `run_cli`, plus the interactive loop (`run_edit`) and the
  script runner (`run_script`). **Done** for `new`, `check`, `edit`, `run`.
- `geom/` — meshes for boxes, transforms, the scene of a model with its submodel instances,
  overrides and hides applied (PR 80), camera and view. The other primitives have no mesh yet.
- `ui/` — the window: viewport, camera control, the command field and its output. Panels,
  sliders and picking are planned.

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
  session supplies (the workspace's child source, relative to the folder of the model file;
  `FileChildSource` for commands that do not edit). Each
  instance chain gets its own copies of the child's nodes, so the same file included twice
  is independent, and include cycles are caught. The graph is expanded over every loadable
  instance, to any depth, and applies the overrides (D54, D55, PR 76): an override replaces
  the expression of its target in that chain's copy, is read in the scope of the model that
  holds it, and the outermost one wins. Stale overrides and entries on or below an unresolved
  instance are ignored, and hides do not change evaluation. `parameter_value(chain, id)` and
  `dimension_value(chain, shape, index)` give the value inside an instance chain, for the
  scene; `shift_value`, `rotate_value` and `position_value` take a chain too (PR 80).
- `geom::build_scene` (PR 80, [#45](https://github.com/en-em/UltraSimple/issues/45)) — builds
  the scene of a model that has been evaluated. With a child source it takes each child from
  the source, so a model that is open in the session is seen with its unsaved edits, copies
  it to evaluate it, and reads the numbers of its shapes and placements from the outermost
  evaluator by instance chain, so the overrides of the containers apply. A shape is left out
  when a container hides it; the hide is looked up by the path of ids from the container
  that holds it. Without a source it reads each child from its file and shows it as that
  file defines it. The window builds the scene again after every command that succeeds.
- `cmd::Workspace` (D56, PR 78) — the models that are open at the same time. For each model,
  found by file identity: the document, its last loaded or saved snapshot and a revision that
  grows with every change. It serves child files to the evaluator and the scene from memory
  for an open model and from disk for any other, so a container sees the unsaved edit of a
  child. It also holds the undo and redo history: one entry holds the snapshots of all the
  models one command changed. It is not copyable or movable, since child sources point to it.
- `cmd::Command` — one parsed text command (a variant with one struct per command).
  `cmd::Session` executes it and returns an `Outcome` (`ok`, `message`, `quit`,
  `confirmation_needed`). A session is one window's view of a model: it owns a workspace
  through a `shared_ptr` and refers to its current model by id, and it can be moved but not
  copied. It also keeps `base_directory()`, the folder of the model file, made absolute once
  when the session is created, `unresolved_submodels()` and `unsaved_files()`; the `sub`
  command lives in `session_submodels.cpp`, `set` in `session_set.cpp` and `set!`, `unset!`,
  `hide` and `show` in `session_overrides.cpp`. `set` with a path
  through submodels opens the models on the way in the workspace and edits the last one with
  `apply_set`, the same code as for the current model (PR 79). Several sessions sharing one
  workspace, one per window, is future work ([#72](https://github.com/en-em/UltraSimple/issues/72)).
- `core::Reference` (D52) — a list of segments, each a name or a UUID, with the head resolved
  in the model that holds the expression. It replaces the string-typed `QualifiedName`, and
  is also the type of an override or hide target (D55).

Separation of concerns: a **serializable document** (JSON-shaped) and an **evaluated
scene** (numeric geometry). Undo restores document snapshots; the scene is rebuilt or
patched from the document.
