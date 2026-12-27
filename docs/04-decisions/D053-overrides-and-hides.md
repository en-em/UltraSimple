# D53 — Overrides and hides

Status: Accepted; built (storage PR 71, evaluation PR 76, commands PR 80)

## Decision

**Overrides and hides.** `set! <path> = <expr>` overrides a parameter or a shape dimension of a child, at any depth (D55); `unset! <path>` clears the override; `hide <path>` and `show <path>` hide and show a shape of a child. The `!` marks the intent: `set!` changes only the container's copy and fails with a hint to use `set` on a name that is not inside a submodel, while `set` on a name inside a submodel edits that model (D56). The overridden value must be a pure number in the file that defines it (D5). The override value is an **expression** written in the container's scope: the container's parameters and the values of its children, including other instances (D52). In the file each `submodels` entry gets `overrides` and `hidden` lists keyed by a path of UUIDs (D55), each entry also carrying the name as a label for messages when the child is unavailable (§8.3). Names are what users enter and see; UUIDs are stored (D26). An override whose target was deleted in the child, or is no longer a pure number there, is **stale**: it stays in the file, is not applied (the child's own value is used), and is flagged in `list` and with a load warning until the user fixes it with `set!` or `unset!` (D19). Overrides and hides are part of the document snapshot, so undo and redo cover them (D43); deleting a submodel deletes them. Decided 14 Dec 2026; resolves §16 item 6. Refined on 22 Dec 2026 by D55 (any depth, dimensions) and D56 (`set` inside a submodel); where they differ, D55 and D56 apply. Storage and the stale check on load built in PR 71, evaluation in PR 76, the commands in PR 80

## Built in PR 80

- `set!`, `unset!`, `hide` and `show` translate the names of the path to ids by walking down through the files of the children, so renames keep working; the stored label is the names after the submodel.
- Errors name things, never ids, and a failed command changes nothing (D43): an unknown submodel, parameter, shape or field, a field the shape lacks (with the fields it has), a target that is not a plain number, an unresolved submodel on the way, a cycle.
- Deleting a container entity that an override expression uses asks for confirmation naming the override, and then removes only the override (D44).
- `unset!` and `show` find a stale entry by its label when its name no longer resolves, so it can still be removed.

## Rationale

One dedicated verb keeps overrides distinct from local parameters; UUID keys survive renames
