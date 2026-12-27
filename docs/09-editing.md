## 9. Editing

### 9.0 Undo/redo (D43)

- Before every command that changes the model, `Session` takes a snapshot of the document
  (`io::snapshot`). Undo restores the previous snapshot (`io::build_document`) and keeps the
  current one for redo; a new edit clears the redo stack.
- A command is all-or-nothing: if it fails, or the model no longer evaluates afterwards, the
  snapshot is restored and nothing is recorded.
- The history is held by the workspace of open models (D56), one history for the session, no
  depth limit. An entry holds the snapshots, taken before the command, of every model the
  command changed, and `undo` and `redo` put all of them back together.
- `dirty()` is true when any open model differs from its last loaded or saved snapshot, so
  undoing back to the saved state counts as clean.
- `use` only moves the working coordinate system; it is not undoable.
- A `set` that edits a nested model records the snapshot of that model (D56, PR 79): `undo`
  restores it, and `dirty()`, `save` and `quit` cover it (section 9.4).
- `set!`, `unset!`, `hide` and `show` change this model only (they are stored in the
  submodel entry), so each is one undo step of this model (PR 80).

### 9.1 Text command language

One command per line. Blank lines and lines starting with `//` are ignored. Names are plain
identifiers (letters, digits, `_`, not starting with a digit). Vectors are written
`(a, b, c)` and each part is an expression.

| Command | Meaning |
|---------|---------|
| `param [name] = expr` | New parameter. The `=` is always required |
| `box [name] [size=(w,h,d)] [position=(x,y,z)] [in=cs] [color=#rrggbb] [opacity=0..1]` | New box; default size `(1,1,1)`, position zero, placed in the working coordinate system |
| `cs [name] [parent=cs] [identity \| shift=(x,y,z) rotate=(rx,ry,rz)]` | New coordinate system; the parent defaults to the working one |
| `sub name [path] [in=cs]` | Add a submodel (D50, section 9.3). The path defaults to `name.usm` and is relative to the folder of the model file |
| `set name = expr` | Change a parameter |
| `set name.field = expr` | Change `width`, `height`, `depth`, `color` or `opacity` of a box |
| `set name.field = (a, b, c)` | Change `size` or `position` of a box, `shift` or `rotate` of a coordinate system |
| `set sub.name = expr`, `set sub.sub.name.field = expr` | Change a value inside a submodel, at any depth (D56, PR 79). The command edits the model that holds it, and names in the value are resolved in that model; see section 9.4 |
| `set! sub.name = expr`, `set! sub.shape.field = expr` | Override a parameter or a dimension of a child, at any depth, with an expression of this model (D53, D55, PR 80); see section 9.4 |
| `unset! sub.name`, `unset! sub.shape.field` | Remove the override; an error if there is none (PR 80) |
| `hide sub.shape`, `show sub.shape` | Hide or show a shape of a child, at any depth; hiding a hidden shape or showing a shape that is not hidden is an error (PR 80) |
| `attr key = value` | Set a text attribute of the model, replacing any value the key already had (D49) |
| `attr shape.key = value` | Set a text attribute of a shape; the shape is the part before the first dot |
| `unattr key`, `unattr shape.key` | Remove an attribute; it is an error if there is no such key |
| `rename old new` | Rename any entity; expressions keep working |
| `delete name [force]` | Delete with dependents (D44); overrides that use the deleted name go too (section 9.4) |
| `move shape to cs` | Place a shape in another coordinate system (D45) |
| `use cs` | Set the working coordinate system for new boxes and systems |
| `list` | Show coordinate systems, parameters (with values), shapes with their attributes, submodels with their overrides and hides, and the model's attributes |
| `undo`, `redo` | Step through the history |
| `save` | Write the model file, and every other open model that has unsaved changes |
| `quit` | Leave; `edit` warns once if there are unsaved changes and names the files |
| `help` | Show the command summary |

Automatic names: when a name is omitted the new entity is called `<prefix><n>` with the
lowest `n` that is free (`box1`, `CS1`, `param1`). New names must not clash with any existing
name.

Attribute values: `attr title = two words` stores `two words`; `attr b.note = "  padded  "`
stores the spaces; `attr q = "say \"hi\""` stores `say "hi"`; `attr b.empty = ""` stores
an empty value. A `//` inside a value is kept, because only a whole line starting with `//` is
a comment. The old form `attr b mass = 5` is rejected with a hint to write `attr b.mass = 5`.

### 9.2 Config file (D41)

JSON, for example `{"name_prefixes": {"box": "Block", "cs": "frame", "param": "p"}}`.
Location: `%APPDATA%/UltraSimple/config.json` (Windows), `~/Library/Application
Support/UltraSimple/config.json` (macOS), otherwise `$XDG_CONFIG_HOME` or `~/.config`, then
`ultrasimple/config.json`. `--config <file>` replaces it and must exist. An invalid prefix, a
value that is not a string, or an unknown key is ignored with a warning.

### 9.3 Submodels: `sub` (D50 and D51)

```
sub <name> [<path>] [in=<cs>]
```

- **name** — required; a plain identifier, unique among all entities. It is the handle for the
  override, hide and reference syntax (`name.param`).
- **path** — optional. If omitted it is `<name>.usm` (`sub leg` means `leg.usm`). A given path is
  used as written; no suffix is added. It may be quoted like an attribute value, so
  `sub leg "parts/oak leg.usm"` works.
- **in=cs** — optional; defaults to the working coordinate system. The instance sits at that
  system's origin. To offset or rotate it, create a coordinate system and place the submodel
  there.

Path rules:

- A relative path is relative to the folder of the container's `.usm` file, never to the
  current working directory. The session makes that folder absolute once, when it is created
  (`Session::base_directory()`). The shell's tab-completion works from the working directory
  and can differ from the container's folder.
- The path is stored as written, with `\` turned into `/`.
- Absolute paths, drive letters and empty paths are errors. `..` is allowed.
- A session without a file (a model that was never given a path) cannot add submodels.

What `sub` checks. It fails and changes nothing if the file is missing or is not a valid model,
if the child does not evaluate on its own, if the child would include the container directly or
through other submodels, or if the name is taken. The message shows the chain, for example
`a.usm -> b.usm -> a.usm`. Cycles are found by **file identity** (`std::filesystem::equivalent`),
not by path text, so differently cased paths, symbolic links and `..` cannot hide one; for a
file that does not exist yet the normalised path text is compared. The chain is followed to a
depth of 32; a deeper chain is refused with a message that says so. Including the same file twice,
or through two children, is not a cycle. A file further down the chain that cannot be read ends
that branch and is not a problem of this submodel.

What is stored. The file has an optional top-level `submodels` array, always written; the
format stays version 1 (D38). Each entry has `id`, `name`, `path` (as written) and
`coordinate_system`, and the `overrides` and `hidden` lists of §8.3 (stored since PR 71, set
by the commands of section 9.4). Tombstones have the kind `submodel`. Undo restores the
instance record. The child's geometry is regenerated and never saved (D14). Deleting a
coordinate system also deletes the submodels placed in it (D44), and `rename` works as for
other entities.

Unresolved instances (D51). Loading checks every child file. A submodel whose file is missing
(`file not found`), unreadable, invalid (`not a valid model file: ...`), does not evaluate
(`does not evaluate: ...`) or would include itself (`it would include itself: a.usm -> b.usm ->
a.usm`) stays in the container, is saved unchanged, and produces a load warning such as
`submodel 'leg': leg.usm: file not found`. `list` shows `leg (submodel, unresolved: file not
found) -> leg.usm in up`, and `leg (submodel) -> leg.usm in up` for a usable one, under a
`Submodels:` heading. The status is read from the files each time, so it follows the disk; a
model that is open in the workspace is read from memory, so it follows its unsaved edits
instead (D56). A
new expression that refers to an unresolved submodel is refused with `submodel 'leg' is
unresolved (...), so it cannot be used in an expression`. It resolves again through the reload
prompt (D15, [#24](https://github.com/en-em/UltraSimple/issues/24)).

Tracking: [#17](https://github.com/en-em/UltraSimple/issues/17),
[#18](https://github.com/en-em/UltraSimple/issues/18),
[#19](https://github.com/en-em/UltraSimple/issues/19) and
[#26](https://github.com/en-em/UltraSimple/issues/26) are built.

### 9.4 `set` inside a submodel, overrides and hides (D52 to D56)

`set` inside a submodel (D56) is built ([#74](https://github.com/en-em/UltraSimple/issues/74),
PR 78 and PR 79). The commands for overrides and hides, `set!`, `unset!`, `hide` and `show`,
are built too ([#69](https://github.com/en-em/UltraSimple/issues/69), PR 80), on the storage
(§8.3, PR 71) and the evaluation ([#68](https://github.com/en-em/UltraSimple/issues/68),
PR 76).

```
set! leg.height = table_height / 2            override a parameter of submodel leg
set! leg.foot.width = 0.3                     override a dimension of a shape of leg
set! foo.bar.baz.box1.height = param1         override at any depth
unset! leg.height                             remove the override
hide leg.foot                                 hide a shape of leg
hide foo.bar.baz.box1                         hide at any depth
show leg.foot                                 show it again
```

- The path starts with a submodel of this model and passes through submodels; the last name
  is a parameter or a shape field (`set!`, `unset!`) or a shape (`hide`, `show`). Names are
  translated to ids by walking down through the files of the children, so what is stored
  is a path of ids (§8.3) and a rename anywhere keeps it working. The label stored with it is
  the names after the first one, such as `foot.width`.
- The value of `set!` is an expression in the container's scope. It may use the container's
  parameters and values read from children (`leg.width`, `other.height`, `a.b.height`). It is
  one expression: a vector such as `(1, 2, 3)` is refused, and so are positions, shifts and
  rotations, which a reference cannot name yet.
- The target must be a pure number in the file that defines it (D5). A shape field is named by
  its field name; a shape type that lacks the field gets an error that lists the fields it
  has (`shape 'foot' of leg.usm has no field 'radius' (it has: width, height, depth)`).
- Setting an override that already exists replaces it (`Replaced the override of leg.h`).
  `unset!` of a path that has no override is an error. If the name in the path no longer
  exists in the child (the entry went stale because the parameter was deleted there),
  `unset!` and `show` find the entry by its stored label, so it can still be removed.
- `set!` with a path that does not pass through a submodel fails with a hint to use `set`:
  `set! height = 1` is refused when the line is read, and `set! t.h = 1`, where `t` is a
  parameter of this model, is refused with `'t' is a parameter, not a submodel ...`.
- Errors name things, never ids: an unknown submodel, parameter, shape or field; an
  unresolved submodel anywhere on the path (D51); a target that is not a plain number; a
  cycle (the message of the evaluator, with the path across instances). A failed command
  changes nothing (D43).
- When a model in between overrides the same value, the outermost override wins; the inner
  one stays stored (D55).
- The override replaces the expression in that chain of instances only. If the child has
  `height = width` and the container sets `child.width = 42`, then `height` is 42 in that
  instance. If the container sets `child.width = child.height`, that is a cycle and the
  command fails with the path (D54).
- `list` shows, under the instance, one line per override and one for hides:
  `height = table_height / 2  (leg.usm: 0.9)`, `hidden: foot`. The part in parentheses is
  the value the target has in the file that defines it. A stale override is marked:
  `height = 0.7  [stale: parameter deleted in leg.usm]`, and a stale hide is marked after its
  name in the `hidden:` line. Deep targets show the path of names, for example
  `foot.width = 0.3`.
- Undo and redo cover all four commands, `rename` of a submodel or of a container parameter
  changes nothing stored, and deleting the submodel deletes its overrides and hides.
- Deleting a container parameter (or anything) that an override expression uses asks for
  confirmation, naming the override (`Deleting 't' would also delete: the override leg.h`),
  and with `force` removes only that override; the submodel stays (D44).

**`set` inside a submodel (D56).** `set` with a path that passes through a submodel edits the
model at the end of the path, as if it were open in a window of its own:

| | `set foo.bar.baz.box1.height = X` | `set! foo.bar.baz.box1.height = X` |
|---|---|---|
| Names in `X` are resolved in | `baz`, the model that holds `box1` | this model |
| What changes | the file of `baz`, so every instance of it | this model's override for this chain of instances |
| The target must be | anything that can be set in `baz` | a pure number in `baz.usm` (D5) |
| Undo restores | `baz` (and the models changed with it) | this model |

- How the path is read. It starts with a submodel of this model. Each following name that is a
  submodel of the model reached is passed through, and the last one or two names are `name`
  or `name.field` in the model reached. A submodel on the way that is unresolved is an error
  (D51) and nothing changes. More than two names after the last submodel is an error that
  names the file.
- `set foo.bar.baz.box1.height = 42` is fine. `set foo.bar.baz.box1.height = param1` fails
  unless `baz` has a name `param1`; the message starts with the file (`baz.usm: ...`) and names
  the unknown name. If the value is valid in this model, the message ends with a hint:
  `the value is valid in this model, so 'set! foo.bar.baz.box1.height = param1' would
  override the target here with it` (PR 80). There is no separate error yet for a command
  that names things in two models; the hint covers the common case, and the error comes
  when the other commands accept such paths.
- The message of a successful `set` names the file that changed and how many instances of it
  this model has, counted once everything is expanded and with files matched by identity, so
  the same file reached by two paths counts as one model: `baz.usm changed; used once in this
  model`, `baz.usm changed; used 3 times in this model`. If the edit made overrides or hides
  stale, in this model or in another open one, the message adds `; 1 override became stale
  (kept, not applied)`.
- The edited model and this model must both still evaluate afterwards; otherwise nothing
  changes. Overrides elsewhere that target the edited value become stale if it stops being a
  pure number, as in §8.3.
- The session keeps the edited model in memory until `save`. A model opened by a path stays
  open for the rest of the session. Containers see the unsaved edit, in `list`, in
  evaluation and in the checks for unresolved submodels and stale overrides. `save` writes the
  current model and every other changed model and reports each file, a failed write not
  hiding the others. `quit` in `edit` warns once and names the unsaved files (`You have
  unsaved changes in baz.usm. ...`). `run` writes nothing without `save`; at the end, or at an
  error, it notes that changes are unsaved.
- `rename`, `delete`, `move` and `attr` will accept the same paths later, and then a command
  that names things in two models is an error.
- The workspace and `set` inside a submodel are tracked in
  [#74](https://github.com/en-em/UltraSimple/issues/74); separate windows for several models
  are future work ([#72](https://github.com/en-em/UltraSimple/issues/72)).
