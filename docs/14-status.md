## 14. Status

- Milestones 1–6 and 6a are complete. Milestone 7 is in progress: submodels can be added with
  `sub`, are stored in the file, listed, deleted with their coordinate system, checked at
  load (unresolved ones are kept and reported), and survive undo, redo, save and load
  (PR 29, PR 31). Expressions can read parameters and box dimensions through submodels to
  any depth (PR 65). The MIT license is in place (PR 15).
- A model can be created, edited with text commands (boxes, coordinate systems, parameters,
  color, opacity, text attributes, submodels, and overrides and hides of submodels), undone,
  saved, loaded and evaluated from the command line.
- Designed on 14 Dec 2026: nested references (D52, built in PR 65), override and hide
  commands (D53) and evaluation over an expanded graph (D54, built in PR 65 for nested reads
  and in PR 76 for overrides). D30 was redone because cycles can span models.
- Designed on 22 Dec 2026: overrides and hides at any depth and on shape dimensions, with the
  outermost override winning (D55, which supersedes D17), and `set` on a name inside a
  submodel resolved in the model it leads to, with a workspace of open models (D56). Built in
  PR 71: the storage of overrides and hides as paths of ids, with load warnings for stale
  entries found through the chain of child files.
- Built in PR 76 ([#68](https://github.com/en-em/UltraSimple/issues/68)): the evaluator
  expands the graph over every loadable instance and every override path, applies overrides
  on parameters and dimensions at any depth with the outermost winning, ignores stale
  overrides and entries on unresolved instances, reports cycles across models with names, and
  gives values inside an instance chain.
- Built in PR 78 and PR 79 ([#74](https://github.com/en-em/UltraSimple/issues/74), D56): the
  workspace of open models, with one history and the session on it (PR 78); `set` with a path
  through submodels, which edits the model the path leads to and checks that it and the
  current model still evaluate, with `save` writing every changed model, `quit` naming the
  unsaved files, child checks that see unsaved edits, and a count of overrides that became
  stale (PR 79).
- Built in PR 80 ([#69](https://github.com/en-em/UltraSimple/issues/69), D53, D55): the
  commands `set!`, `unset!`, `hide` and `show`, at any depth and on shape dimensions, with
  named errors, undo and redo, `list` lines for overrides and hides with stale marks, the
  removal of an override when a container parameter that it uses is deleted, and the hint to
  use `set!` in the error of `set` when the value fits only this model.
- Built in PR 80 ([#45](https://github.com/en-em/UltraSimple/issues/45)): the scene shows
  submodel instances as the session has them. A child is taken from the open models, so a
  `set` inside a submodel shows at once, before `save`. Overrides apply to the dimensions,
  positions, shifts and rotations of shapes inside an instance, the outermost one winning, and
  hidden shapes are left out. Until then the scene read every child from its file and ignored
  overrides and hides, so these commands changed nothing in the window.
- Built in [#84](https://github.com/en-em/UltraSimple/issues/84) (D58, section 18): editing
  in the window. Parameters can be pinned (`pin`, `unpin`; the `controls` array of the file,
  with load warnings, kept through undo, redo and save). Slider drags run under a gesture and
  are one undo step. The window has an editing bar at the top right with a slider and a field
  for each pin of the active model, so `edit` moves it to the model being edited; a derived
  parameter gets a field only. Its logic is tested without a window (`ui::ControlBar`); the
  drawing itself is checked by hand.
- Next, in milestone 7 ([#16](https://github.com/en-em/UltraSimple/issues/16)): attributes
  on submodels, changing a path and the reload prompt still need design.
