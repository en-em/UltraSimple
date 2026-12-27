# D56 — set resolves names in the target model

Status: Accepted; built (PR 78, PR 79, and the `set!` hint in PR 80)

## Decision

**`set` resolves names in the target model.** In `set <path> = <value>` the path is split at the last submodel it passes through, and the command is carried out in that model as if the model were open in a window of its own and the command were typed there. `set foo.bar.baz.box1.height = 42` edits the model of `baz`. `set foo.bar.baz.box1.height = param1` looks `param1` up in `baz` and fails if `baz` has no such name, with a hint that `set!` evaluates its value in the current model instead (D55). The edit changes the **file** of that model, so every instance of it, wherever it is included, changes; the message says which file changed and how many instances of it the current model has. A command that names things in two different models is an error. Several models can change in one command, so the session keeps a **workspace**: the models it has opened, each with its document, its saved state and a dirty flag, served to the evaluator and the scene from memory, so unsaved edits of a child are seen by its containers. For now a session has one history: an entry holds the snapshots of every model the command changed, and `undo` restores them all (D43). `save` writes every changed model, and `quit` warns and names the unsaved ones. A command is all-or-nothing across models: the edited model and the current model must both still evaluate, or nothing changes (D34). Other editing commands (`rename`, `delete`, `move`, `attr`) will take hierarchical names by the same rule later. Editing several models in separate windows is future work ([#72](https://github.com/en-em/UltraSimple/issues/72)). Implementation: [#74](https://github.com/en-em/UltraSimple/issues/74). Decided 22 Dec 2026; **built** in PR 78 (the workspace, and the session on it) and PR 79 (`set` inside a submodel); the hint to use `set!` was added in PR 80 ([#69](https://github.com/en-em/UltraSimple/issues/69))

## Built, and what is not

- The workspace holds one entry per file identity, so the same file reached by two paths is one model. A model opened by a path stays open for the rest of the session.
- `set` carries out the command in the model at the end of the path with the same code as for the current model, then checks that the edited model and the current model still evaluate. If not, the edited model is put back.
- The checks of a child (`submodel_problem`, `find_unresolved`, `find_stale`) and the child sources read an open model from memory and any other model from its file.
- The hint (PR 80): when the value fails in the edited model but is valid in the current one, the error ends with `the value is valid in this model, so 'set! <path> = <value>' would override the target here with it`. A vector value gets no hint.
- Not built yet: a separate error for a command that names things in two models; it comes when the other commands accept hierarchical names. Until then the hint covers the common case, and a name that only the current model has is reported as unknown in the file that was edited.

## Rationale

The same meaning as editing the model on its own; no name is silently captured from another model
