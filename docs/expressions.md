## 7. Expression language

- Grammar: numbers, identifiers, `+ - * /`, unary minus, parentheses, function calls.
- Functions: `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan` (one argument each).
- Angles in degrees; conversion handled at the function boundary so a future unit system
  can replace it without touching the parser.
- Reserved for future: conditionals (`if`, comparisons), unit suffixes.
- Errors: parse errors, unknown identifier, cycle, domain error, division by zero. Messages
  name the parameter or shape that owns the expression.

### 7.1 References

- A reference is a name (`w`, `C1.height`) or an identity reference (`@<uuid>`,
  `@<uuid>.height`). The part before the first dot is the **head**; the rest is handed to
  the entity the head names.
- A name that matches several entities is an error that asks the user to rename one.
- A reference to a deleted entity reports the entity's old name.
- Only parameters are scalars; a shape name alone is not a value.
- Nested references (`a.b.c`) can be read (D52, [#20](https://github.com/en-em/UltraSimple/issues/20),
  built in PR 65):
  - Each segment after the head is resolved in the scope the previous one names: a submodel
    names its child model, a shape names its fields, a parameter ends the path.
  - Readable: a child's parameters (`leg.height`) and its shapes' dimensions
    (`leg.foot.width`), to any depth (`a.b.height`). The value is the one after the
    instance's overrides (D54); overrides are not evaluated yet, so today it is the child's
    own value.
  - Identity form: `@<submodel>.@<parameter>`, `@<submodel>.@<shape>.width`,
    `@<a>.@<b>.@<parameter>`. Users type and see names, and error messages never show ids;
    the translation uses the loaded child. A reference keeps the old name as a fallback label
    when the child is unavailable.
  - Child files are loaded when an expression needs them, relative to the folder of the
    file that holds the submodel. The same file included twice gives independent instances.
  - Errors: through an unresolved submodel — `submodel 'leg' is unresolved (file not found),
    so 'leg.height' cannot be used`; an ambiguous name in the child names the child file; a
    name deleted in the child reports its old name from the child's tombstones.
  - Not defined: fields such as `leg.foot.x` or `leg.foot.dimensions.x`; a box has `width`,
    `height` and `depth` (§7.2).
  - The string-typed qualified name is replaced by the structured `Reference` type.
- Whatever a reference can name, an override can replace and a hide can hide (D55); the same
  field names of §7.2 end an override target.

### 7.2 Shape fields (usable after `shape.`)

| Shape | Fields (in dimension order) |
|-------|-----------------------------|
| box | `width`, `height`, `depth` |
| pyramid | `width`, `depth`, `height` |
| cone | `radius`, `height` |
| truncated cone | `bottom_radius`, `top_radius`, `height` |
| sphere | `radius` |
| truncated pyramid | none yet (see §16) |

**TODO (design):** finalize grammar (EBNF) and error message format.
