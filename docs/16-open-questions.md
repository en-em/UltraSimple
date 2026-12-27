## 16. Open design questions (TODO design)

Resolved for milestone 6 (see D38–D46): command grammar, coordinate-system transforms,
naming and the working coordinate system. Resolved for milestone 6a (D47–D49): the
attribute value type, the attribute commands and attributes on the model. Resolved for
milestone 7 so far: the `sub` command, the path base and unresolved children (D50, D51),
nested references (D52), override and hide commands (D53), evaluation across instances
(D54), overrides at any depth and on dimensions (D55) and `set` inside a submodel (D56).
Decided but not built: several models and windows (D57) and the editing bar and selection
(D58), under [#81](https://github.com/en-em/UltraSimple/issues/81).

Still open. Items for milestone 7 are GitHub issues under
[#16](https://github.com/en-em/UltraSimple/issues/16); discuss and settle them there, then record
the decision in §4.

1. **Truncated pyramid.** Its five dimensions have no field names yet.
2. ~~**Qualified identifiers.**~~ Resolved by D52 ([#20](https://github.com/en-em/UltraSimple/issues/20))
   and built for reads (PR 65).
3. **Other primitives.** Only `box` can be created from text commands.
4. **Grammar document.** An EBNF for expressions and commands, and a fixed error message
   format (§7.2 TODO).
5. **Attributes on submodels.** Same commands as for shapes; decide how a container shows and
   overrides the attributes of a contained model.
   [#23](https://github.com/en-em/UltraSimple/issues/23)
6. ~~**Override and hide commands.**~~ Resolved by D53 and D55
   ([#21](https://github.com/en-em/UltraSimple/issues/21)) and built: storage in PR 71,
   evaluation in PR 76 ([#68](https://github.com/en-em/UltraSimple/issues/68)), the commands
   in PR 80 ([#69](https://github.com/en-em/UltraSimple/issues/69)).
7. **Removing and replacing submodels.** `delete` already covers removal with dependents (D44);
   decide whether a command can change the path of an existing instance.
   [#27](https://github.com/en-em/UltraSimple/issues/27)
8. **Reload prompt.** How `edit` and `run` detect and resolve a changed or unresolved child
   (D15, D19, D51). [#24](https://github.com/en-em/UltraSimple/issues/24)
9. ~~**Workspace of open models and `set` inside a submodel (D56).**~~ Resolved by D56 and
   built in PR 78 (the workspace, with the session on it, one history, the evaluator and the
   scene served from memory) and PR 79 (`set` inside a submodel, `save` of all changed models,
   `quit` naming them), as [#74](https://github.com/en-em/UltraSimple/issues/74); the hint to
   use `set!` came with PR 80 ([#69](https://github.com/en-em/UltraSimple/issues/69)). What is
   left of it: a separate error for a command that names things in two models, which waits
   for the other commands to accept hierarchical names. Separate windows are now decided in
   D57 ([#72](https://github.com/en-em/UltraSimple/issues/72)).
10. **Several models and graphical editing (D57, D58).** Decided; to be built as
    [#82](https://github.com/en-em/UltraSimple/issues/82) (active model),
    [#83](https://github.com/en-em/UltraSimple/issues/83) (windows),
    [#84](https://github.com/en-em/UltraSimple/issues/84) (editing bar) and
    [#85](https://github.com/en-em/UltraSimple/issues/85) (picking). Left open inside them: how
    a window shows the active model when it is not the viewed one, and the highlight style of a
    selected shape.

Items 1, 3 and 4 have no issue yet; they are not part of milestone 7.
