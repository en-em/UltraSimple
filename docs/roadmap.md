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
| 7 | Submodels: references, overrides, hides, reload prompt | In progress; tracking issue [#16](https://github.com/en-em/UltraSimple/issues/16). Done: the `sub` command and file storage (PR 29), unresolved instances and include cycles by file identity (PR 31), nested reads through submodels (PR 65, [#20](https://github.com/en-em/UltraSimple/issues/20)), storage of overrides and hides at any depth with the stale check on load (PR 71, [#67](https://github.com/en-em/UltraSimple/issues/67)). Designed (D53–D56): evaluation over every instance ([#68](https://github.com/en-em/UltraSimple/issues/68)), the commands ([#69](https://github.com/en-em/UltraSimple/issues/69)), `set` inside a submodel ([#74](https://github.com/en-em/UltraSimple/issues/74)). Open: attributes on submodels, changing a path, the reload prompt |
| 8 | Geometry generation (meshes, 4x4 transforms) | After 7 |
| 9 | Graphics: viewport, camera, GUI panels and sliders | After 8 |
| 10 | Polish: attributes UI, colors, opacity, config file | Last |

---

## 13. Session protocol

- Start: upload PROJECT.md; state the goal for the session.
- During: resolve open TODOs; append decisions to §4.
- End: update §14 Status; regenerate PROJECT.md for download.

---

## 14. Status

- Milestones 1–6 and 6a are complete. Milestone 7 is in progress: submodels can be added with
  `sub`, are stored in the file, listed, deleted with their coordinate system, checked at
  load (unresolved ones are kept and reported), and survive undo, redo, save and load
  (PR 29, PR 31). Expressions can read parameters and box dimensions through submodels to
  any depth (PR 65). The MIT license is in place (PR 15).
- A model can be created, edited with text commands (boxes, coordinate systems, parameters,
  color, opacity, text attributes and submodels), undone, saved, loaded and evaluated from the
  command line.
- Designed on 14 Dec 2026: nested references (D52, built in PR 65), override and hide
  commands (D53) and evaluation over an expanded graph (D54, built only as far as nested
  reads need). D30 was redone because cycles can span models.
- Designed on 22 Dec 2026: overrides and hides at any depth and on shape dimensions, with the
  outermost override winning (D55, which supersedes D17), and `set` on a name inside a
  submodel resolved in the model it leads to, with a workspace of open models (D56). Built in
  PR 71: the storage of overrides and hides as paths of ids, with load warnings for stale
  entries found through the chain of child files.
- Next, in milestone 7 ([#16](https://github.com/en-em/UltraSimple/issues/16)): the expanded
  graph over every instance and every override path with cross-model cycle messages
  ([#68](https://github.com/en-em/UltraSimple/issues/68)), then the `set!`, `unset!`,
  `hide` and `show` commands ([#69](https://github.com/en-em/UltraSimple/issues/69)); `set`
  inside a submodel needs the workspace of D56
  ([#74](https://github.com/en-em/UltraSimple/issues/74)). Attributes on
  submodels, changing a path and the reload prompt still need design.

---

## 15. TODO (user)

- [X] Decide override conflict handling (§6, cases 1–3).
- [X] Confirm GUI toolkit (§10) — Dear ImGui + GLFW.
- [X] Confirm CI / dependency management (§11) — GitHub Actions + vcpkg.
- [X] Additional primitives / attributes — GUID scheme adopted.
- [X] Preferred application name — UltraSimple.
- [X] Decide whether GUIDs are UUIDv4 or short random strings — UUIDv4 (D25).
- [X] Decide whether attribute values are text or may be numbers too — text only (D47).
- [X] Decide the `sub` syntax, path base and unresolved children — D50, D51.
- [X] Confirm license — MIT, with a note on AI-generated material (README, PR 15).
- [X] Decide nested references, override and hide syntax and evaluation across models —
  D52, D53, D54.
- [X] Decide overrides at any depth, dimension overrides and `set` inside a submodel — D55,
  D56 (D5 kept).

---

## 16. Open design questions (TODO design)

Resolved for milestone 6 (see D38–D46): command grammar, coordinate-system transforms,
naming and the working coordinate system. Resolved for milestone 6a (D47–D49): the
attribute value type, the attribute commands and attributes on the model. Resolved for
milestone 7 so far: the `sub` command, the path base and unresolved children (D50, D51),
nested references (D52), override and hide commands (D53), evaluation across instances
(D54), overrides at any depth and on dimensions (D55) and `set` inside a submodel (D56).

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
   ([#21](https://github.com/en-em/UltraSimple/issues/21)); storage built in PR 71, the
   implementation is open ([#68](https://github.com/en-em/UltraSimple/issues/68),
   [#69](https://github.com/en-em/UltraSimple/issues/69)).
7. **Removing and replacing submodels.** `delete` already covers removal with dependents (D44);
   decide whether a command can change the path of an existing instance.
   [#27](https://github.com/en-em/UltraSimple/issues/27)
8. **Reload prompt.** How `edit` and `run` detect and resolve a changed or unresolved child
   (D15, D19, D51). [#24](https://github.com/en-em/UltraSimple/issues/24)
9. ~~**Workspace of open models and `set` inside a submodel (D56).**~~ The rule is decided
   (D56); the implementation (a session that holds several documents, one history, `save` of
   all changed models, the evaluator and scene served from memory) is
   [#74](https://github.com/en-em/UltraSimple/issues/74), and separate windows are
   [#72](https://github.com/en-em/UltraSimple/issues/72).

Items 1, 3 and 4 have no issue yet; they are not part of milestone 7.

---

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
- Submodels can be read from in expressions (PR 65), and overrides and hides are stored and
  checked for staleness on load (PR 71), but they are not evaluated and no command sets them
  yet (D53 to D55 are designed; #68 and #69).
- The evaluator keeps its own copy of the table of shape field names; `core/dimension_fields.hpp`
  holds the shared one, and #68 switches the evaluator over.
- `set` on a name inside a submodel (D56, [#74](https://github.com/en-em/UltraSimple/issues/74))
  is not built: it needs the workspace of open models, and only the current model can be
  edited today.
- Child files are re-read on every `list` and on every edit that adds an expression referring
  to a submodel; there is no cache.
- `list` can still show an identity for a hand-edited reference to an entity that was deleted
  in a child.
- A cycle through the container file itself is found by file identity only when that file
  exists on disk; for a model that was never saved, a differently cased spelling of its own
  name is not recognised.
