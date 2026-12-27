## 8. File format (version 1)

```json
{
  "format_version": 1,
  "attributes": {"title": "Kitchen table", "version": "1.2"},
  "coordinate_systems": [
    {"id": "00000000000000000000000000000001", "name": "origin", "parent": null,
     "shift": ["0", "0", "0"], "rotate": ["0", "0", "0"]}
  ],
  "parameters": [
    {"id": "00000000000000000000000000000002", "name": "w", "expr": "2.5"}
  ],
  "shapes": [
    {"id": "00000000000000000000000000000003", "name": "C1", "type": "box",
     "coordinate_system": "00000000000000000000000000000001",
     "dimensions": ["@00000000000000000000000000000002",
                    "@00000000000000000000000000000002 * 2", "3"],
     "position": ["0", "0", "0"], "color": "#cccccc", "opacity": 1.0,
     "attributes": {"part": "base", "mass": "12.5"}}
  ],
  "submodels": [
    {"id": "00000000000000000000000000000004", "name": "leg", "path": "parts/leg.usm",
     "coordinate_system": "00000000000000000000000000000001",
     "overrides": [], "hidden": []}
  ],
  "tombstones": [
    {"id": "00000000000000000000000000000009", "name": "old_w", "kind": "parameter"}
  ]
}
```

(Real ids are random UUIDv4 values.) The `overrides` and `hidden` lists of a submodel are
described in §8.3; they are empty in this example.

### 8.1 Rules

- Every cross-reference between entities is a UUID; names are labels only.
- Expressions are saved in identity form (D27). A name that is unknown or ambiguous at save
  time is saved as written, and the file still loads.
- The five entity arrays (`coordinate_systems`, `parameters`, `shapes`, `submodels`,
  `tombstones`) and the model's `attributes` object may be absent and then count as empty.
  Optional shape fields (`position`, `color`, `opacity`, `attributes`) have defaults. Saving
  always writes all of them, so a model without submodels has `"submodels": []`.
- Attribute values, in the model and in shapes, are JSON strings (D47). A JSON number found
  in a file is converted to text and the file loads with a warning; booleans, null, arrays
  and objects are a load error with the path, for example `attributes.x` or
  `shapes[0].attributes.x`.
- A submodel entry has the required fields `id`, `name`, `path` and `coordinate_system`, and
  the optional lists `overrides` and `hidden` (§8.3). The `path` is kept exactly as stored:
  relative to the folder of the file that holds the entry, with `/` separators (D50). Loading
  checks the child file only to report whether it can be used (D51) and whether the
  overrides and hides still fit it (D53, D55); nothing from the child is stored in the
  container.
- A deleted submodel leaves a tombstone of kind `submodel`, so its id and name are kept like
  those of any other entity (D23, D29). Its overrides and hides go with it.
- Coordinate systems may appear in any order.
- Unknown fields are ignored and not preserved (D31).
- Cached evaluation results are never saved.

### 8.2 Load policy (D32)

| Problem | Result |
|---------|--------|
| Invalid JSON, missing or mistyped field (for a submodel, for example `submodels[0].path`), malformed UUID, unknown shape type or entity kind, newer `format_version`, an attribute value that is not text or a number | Load fails; the error carries the path in the file |
| A missing field or an invalid target in an override or hide, for example `submodels[0].overrides[1].expr` or `submodels[0].hidden[0].target` | Load fails; the error carries the path |
| Duplicate id, empty name, dangling coordinate system or parent, parent cycle, tombstone clashing with a live entity | That entity is skipped with a warning |
| A submodel entry with a duplicate id, an empty name, an empty path or a coordinate system that does not exist | That entry is skipped with a warning |
| A submodel whose file is missing, unreadable, invalid, does not evaluate or would include itself (D51) | Loads; the instance is kept as unresolved and saved unchanged, with a warning such as `submodel 'leg': leg.usm: file not found`; its overrides and hides are kept and a second warning says so |
| An override or hide that no longer fits the files below it (§8.3) | Loads; kept, not applied, with a warning |
| The same target overridden twice, or a shape hidden twice | Loads; the first is kept, with a warning |
| Duplicate names | Loads; warning asks the user to rename one entity |
| Wrong dimension or position count | Loads; warning |
| A number as an attribute value (model or shape) | Loads; converted to text, with a warning per attribute |

A skipped entity is lost if the file is saved over. `edit` and `run` print the warnings and
say so. An unresolved submodel is not skipped: it is kept, and saving does not change it.

**TODO (design):** schema migration policy for future format versions.

### 8.3 Overrides and hides in the file (D53, D55)

Storage and load warnings were built in PR 71, evaluation in PR 76 (#68) and the commands
`set!`, `unset!`, `hide` and `show` in PR 80 (#69, section 9.4). Each `submodels` entry may
carry two more lists, absent meaning empty and always written:

```json
{"id": "...04", "name": "leg", "path": "leg.usm", "coordinate_system": "...01",
 "overrides": [
   {"target": "@<foot instance uuid>.@<child parameter uuid>", "name": "foot.height",
    "expr": "@<container parameter uuid> / 2"},
   {"target": "@<plate shape uuid>.width", "name": "plate.width", "expr": "2"}],
 "hidden": [{"target": "@<foot instance uuid>.@<foot shape uuid>", "name": "foot.toe"}]}
```

- `target` is a path of identities that starts inside the instance the entry belongs to: the
  ids of the instances to pass through, then the id of the entity. The forms are
  `@<parameter>` (a parameter of the child), `@<instance>.@<instance>.@<parameter>` (a
  parameter of a grandchild), `@<shape>.width` (a dimension of a shape; the field name after
  the last id is text, §7.2) and, for a hide, an id path that ends in a shape id. Every id is
  the id inside the file of the model that holds the entity, so a rename there changes
  nothing here.
- `name` is only a label for messages and for a child that is unavailable, for example
  `foot.height`. The commands set it to the names after the submodel, joined by dots.
- `expr` is an expression in the container's scope, in identity form (D27, D52); it may use
  `@<submodel>.@<parameter>` references to children.
- A target that is not a path of that shape (a name where an id is expected, a field name on
  a hide, an empty path) is a load error with the path, as is a missing field, for example
  `submodels[0].overrides[1].expr`. A target overridden twice, or a shape hidden twice,
  loads with a warning and the first is kept.
- An override or hide is **stale** when its target no longer fits (D53, D55): an instance on
  the way or the parameter or shape was deleted, the field no longer exists, or the
  parameter or dimension is no longer a pure number in the file that defines it (D5). It
  loads, it is kept, and it is reported with a warning such as
  `submodel 'mid': override 'inner.k' is stale: parameter deleted in inner.usm (kept, not
  applied)`. Entries of an unresolved submodel are kept and reported, but not called stale.
