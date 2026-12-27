# D58 — Editing bar, pinned parameters and selection

Status: Accepted; not built ([#84](https://github.com/en-em/UltraSimple/issues/84), [#85](https://github.com/en-em/UltraSimple/issues/85))

## Decision

**The graphics window gets an editing bar, and a click selects a shape and shows its fields.** Every edit goes through the session as a normal command, so it is recorded in the history, checked by the evaluator and written by `save` (D34, D43); the bar holds no model state of its own.

- **Pinned parameters.** `pin <name> [min=..] [max=..] [step=..] [slider|field|both]` and `unpin <name>` choose the parameters of the viewed model that the bar shows. They are stored in the model file as an optional top-level `controls` array in format version 1 (keyed by parameter id, so a rename keeps the pin) and are part of the undo snapshot. The bar shows each as an expression field, a slider (only while the value is a pure number, D5), or both.
- **One undo step per drag.** A slider run is a series of `set` commands with one gesture id; the history merges entries with the same id as the newest, so one `undo` undoes the whole drag.
- **Picking.** A click selects the nearest shape under the cursor, by a ray test in `geom`, not in the window. The selection is kept by the scene path of the shape, so it survives rebuilds. `select <path>` does the same from the command field. **Selecting does not change the active model** (D57).
- **Selection fields.** The bar shows the selected shape's dimensions, position, color and opacity as fields. A shape of a submodel is edited **in the model that defines it**, as `set leg.b.width = x` does (D56).
- **Override check box.** For a shape inside a submodel, each dimension and parameter field has a check box, **unchecked by default**: unchecked edits the child's own file for every instance (`set`), checked edits this instance only (`set!`, D55). An overridden field shows the box checked. Position fields have it disabled, because only parameters and dimensions can be overridden; color and opacity have none and always edit the child's file.

Implementation: [#84](https://github.com/en-em/UltraSimple/issues/84) (bar, `pin`, `controls`) and [#85](https://github.com/en-em/UltraSimple/issues/85) (picking, selection). Design issue: [#81](https://github.com/en-em/UltraSimple/issues/81). Decided 27 Dec 2026.

## Not decided here

Selecting several shapes; moving a shape by dragging; overriding position, color and opacity; a tree of shapes.

## Rationale

The model stays the only owner of state, so the GUI and the command line cannot disagree, and everything the bar does can be tested without OpenGL. Making the default the child's file matches what `set` on a hierarchical name already does; an override is an explicit choice.
