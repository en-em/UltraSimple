# D56 — set resolves names in the target model

Status: Accepted; planned (not built)

## Decision

**`set` resolves names in the target model.** In `set <path> = <value>` the path is split at the last submodel it passes through, and the command is carried out in that model as if the model were open in a window of its own and the command were typed there. `set foo.bar.baz.box1.height = 42` edits the model of `baz`. `set foo.bar.baz.box1.height = param1` looks `param1` up in `baz` and fails if `baz` has no such name, with a hint that `set!` evaluates its value in the current model instead (D55). The edit changes the **file** of that model, so every instance of it, wherever it is included, changes; the message says which file changed and how many instances of it the current model has. A command that names things in two different models is an error. Several models can change in one command, so the session keeps a **workspace**: the models it has opened, each with its document, its saved state and a dirty flag, served to the evaluator and the scene from memory, so unsaved edits of a child are seen by its containers. For now a session has one history: an entry holds the snapshots of every model the command changed, and `undo` restores them all (D43). `save` writes every changed model, and `quit` warns and names the unsaved ones. A command is all-or-nothing across models: the edited model and the current model must both still evaluate, or nothing changes (D34). Other editing commands (`rename`, `delete`, `move`, `attr`) will take hierarchical names by the same rule later. Editing several models in separate windows is future work ([#72](https://github.com/en-em/UltraSimple/issues/72)). Implementation: [#74](https://github.com/en-em/UltraSimple/issues/74). Decided 22 Dec 2026; **Planned**

## Rationale

The same meaning as editing the model on its own; no name is silently captured from another model
