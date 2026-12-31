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
- Submodels can be read from in expressions (PR 65), overrides and hides are stored and
  checked for staleness on load (PR 71), overrides are evaluated (PR 76), and `set!`,
  `unset!`, `hide` and `show` set them (PR 80). Only parameters and shape dimensions can be
  overridden; positions, shifts and rotations cannot, because a reference cannot name them
  yet, and `set!` takes one expression, not a vector.
- The rules for a stale override exist twice: `find_stale` works on file data for the load
  warnings, and the evaluator applies the same rules to documents. They should be kept in
  step, or unified.
- `unset!` and `show` fall back to the label stored with an entry when its target can no
  longer be found by name; the label is the names at the time of `set!` or `hide`, so after
  a rename inside the child it may differ from the current names.
- Evaluating a model loads every submodel file it includes, to any depth, not only those that
  expressions read; with many instances an edit does more work (see also the next item).
- `set` on a name inside a submodel (D56, PR 79) works, with these limits. A model opened by
  a path stays open for the rest of the session. A command that names things in two models
  is not reported as such; the error for a name that only the current model has ends with a
  hint to use `set!` (PR 80). `rename`, `delete`, `move`, `attr` and `unattr` take names of
  the current model only. A model that is open is not checked against its file on disk, so a
  change made outside the session is not noticed until the reload prompt exists
  ([#24](https://github.com/en-em/UltraSimple/issues/24)).
- The child checks (`submodel_problem`, `find_unresolved`, `find_stale`) read an open model
  from memory and any other from its file, and re-read the files on every call; the stale
  count in the message of `set` checks every open model, which costs more with many models.
- Child files are re-read on every `list` and on every edit that adds an expression referring
  to a submodel; there is no cache. The same holds for `set!`, `unset!`, `hide` and `show`,
  which walk the files of the children to translate names to ids.
- The scene is built again from scratch after every command that succeeds. Each child is
  copied and evaluated on its own, and again inside the expanded graph of the model, so a
  model with many instances does more work per command.
- The warnings that loading a child file produces are shown in the scene only for a child that
  is read from its file; for a child that is open in the session the scene takes the
  document from memory and shows none.
- The chain accessors for shifts, rotations and positions in `evaluator_chain.cpp` build
  the same keys as `evaluator.cpp` by hand; a test compares the empty chain with the
  accessors without a chain, which catches a difference, but the format is written twice.
- `list` can still show an identity for a hand-edited reference to an entity that was deleted
  in a child.
- A cycle through the container file itself is found by file identity only when that file
  exists on disk; for a model that was never saved, a differently cased spelling of its own
  name is not recognised.
- A refused command restores the model from its snapshot, which raises its revision although
  the content is unchanged; a window that redraws on a new revision would redraw needlessly.
- The editing bar (#84, section 18) shows and sets the value that the active model has on its
  own. An override that the viewed model makes of the same parameter (`set!`) is not applied
  there and is not marked, so dragging that slider changes the base value while the scene
  keeps using the override.
- A bar slider works on a parameter whose expression is a plain number; a derived parameter
  has a field only. A number typed in that field replaces the formula (`undo` restores it).
  A parameter that holds a number written as an expression, such as `2 * 3`, counts as
  derived.
- The default range of a slider is chosen per window and is not saved; only `min` and `max` in
  the pin keep a range.
- Every change that a slider makes evaluates the active model once for the bar and builds the
  scene again, so a drag on a large model can lag.
- The drawing code of the bar (`draw_bar` in `ui/viewer.cpp`) has no automated test; the
  logic under it does (`ui::ControlBar`, `app::SessionEditor`).
