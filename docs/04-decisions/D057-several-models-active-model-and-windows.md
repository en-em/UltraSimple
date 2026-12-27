# D57 — Several models: the active model and separate windows

Status: Accepted; not built ([#82](https://github.com/en-em/UltraSimple/issues/82), [#83](https://github.com/en-em/UltraSimple/issues/83))

## Decision

**A window has a viewed model and an active model, and several windows can share one workspace.** The **viewed** model is the top model whose scene the window draws. The **active** model is the model that the commands of the window act on; it starts as the viewed model and can be any model of the workspace.

- `edit <path>` makes the model at `<path>` the active one, **in the current window**; the view does not change. The path is a chain of submodel names resolved **from the viewed model**, as in `set` (D56). With the viewed model `moo` and its child `foo`, `edit foo` sends the commands to `foo` while the window still shows `moo`. `edit` with no path returns to the viewed model. The prompt shows the active model when it is not the viewed one.
- `open <path>` opens the model at `<path>` in a **new window** with its own session on the same workspace. The new window behaves like the single window does today: it views that model, it has its own command field and its own `edit`. A model that already has a window is not opened a second time; its window is focused.
- **One undo history for the workspace, shared by all windows** (decided in [#81](https://github.com/en-em/UltraSimple/issues/81)). `undo` and `redo` act on the newest step whichever window made it, and the message names what was undone and in which file.
- The workspace keeps a change counter. A window rebuilds its scene when the counter differs from the one of its last scene, so it follows edits made in another window. A window whose model no longer evaluates keeps its last scene and shows the warning.
- A command asks for a window through its reply (`open_window`); the command layer knows no graphics types. `open` in the command-line shell or in a `run` script is an error. Closing a secondary window loses nothing, because the workspace keeps the model. `quit` closes one window; closing the last one warns once and names the unsaved files (D56).

Implementation: [#82](https://github.com/en-em/UltraSimple/issues/82) (active model, headless) and [#83](https://github.com/en-em/UltraSimple/issues/83) (windows). Question list: [#72](https://github.com/en-em/UltraSimple/issues/72). Decided 27 Dec 2026.

## Not decided here

A file that changes on disk while open ([#24](https://github.com/en-em/UltraSimple/issues/24)); several views docked in one operating-system window; a history per window.

## Rationale

The active model is what `set` already needs (D56), and keeping it apart from the viewed model lets a user edit a child while watching the whole assembly. A shared history matches the one shared workspace: an undo that depended on the window would need a rule for edits that reach other models.
