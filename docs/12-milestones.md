## 12. Milestones

The roadmap is tracked as GitHub milestones: [7: Submodels](https://github.com/en-em/UltraSimple/milestone/1),
[8: Geometry generation](https://github.com/en-em/UltraSimple/milestone/2),
[9: Graphics](https://github.com/en-em/UltraSimple/milestone/3) and
[10: Polish](https://github.com/en-em/UltraSimple/milestone/4). The table keeps the history
and the short state of each one.

| # | Milestone | State |
|---|-----------|-------|
| 1 | Expression engine, dependency graph, cycle detection | Done (PR 1) |
| 2 | Document model with UUID identity, tombstones, name resolution | Done (PR 2) |
| 3 | Model evaluator, qualified names | Done (PR 3) |
| 4 | JSON persistence, `@uuid` references | Done (PR 4) |
| 5 | Identity form on save, command-line tool, PROJECT.md refresh | Done (PR 5) |
| 6 | **Text commands** to add and manipulate geometry, with undo/redo | Done (box and transforms: PR 6; parser and names: PR 7; session, undo, config: PR 11; `edit`, `run`, docs: PR 12) |
| 6a | Text attributes on the model and its shapes: storage, `attr`, `unattr`, `list` (D47–D49) | Done (PR 13) |
| 7 | Submodels: references, overrides, hides, reload prompt | In progress; tracking issue [#16](https://github.com/en-em/UltraSimple/issues/16). Done: the `sub` command and file storage (PR 29), unresolved instances and include cycles by file identity (PR 31), nested reads through submodels (PR 65, [#20](https://github.com/en-em/UltraSimple/issues/20)), storage of overrides and hides at any depth with the stale check on load (PR 71, [#67](https://github.com/en-em/UltraSimple/issues/67)), evaluation over every instance (PR 76, [#68](https://github.com/en-em/UltraSimple/issues/68)), the workspace of open models and `set` inside a submodel (PR 78 and PR 79, [#74](https://github.com/en-em/UltraSimple/issues/74)), the commands `set!`, `unset!`, `hide` and `show` (PR 80, [#69](https://github.com/en-em/UltraSimple/issues/69)). Open: attributes on submodels, changing a path, the reload prompt |
| 8 | Geometry generation (meshes, 4x4 transforms) | Started: boxes, transforms, and the scene with submodel instances, overrides, hides and unsaved edits of a child (PR 80, [#45](https://github.com/en-em/UltraSimple/issues/45)); the other primitives have no mesh yet |
| 9 | Graphics: viewport, camera, GUI panels and sliders | After 8 |
| 10 | Polish: attributes UI, colors, opacity, config file | Last |
