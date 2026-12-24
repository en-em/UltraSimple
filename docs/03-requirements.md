## 3. Functional requirements (clarified)

### 3.1 Primitives

Supported solids: box (rectangular parallelepiped; formerly called "cuboid"), pyramid with
rectangular base, truncated pyramid, cone, truncated cone, sphere. The set is extensible.
Only the box can be created from text commands so far.

### 3.2 Coordinate systems

- Models contain named coordinate systems that can be shifted and rotated arbitrarily
  relative to one another.
- A coordinate system is placed relative to its parent by a **shift** (x, y, z) followed by
  a **rotation** about X, then Y, then Z (degrees). All six components are expressions;
  `identity` means all zeros (D39).
- Every new empty model automatically contains one initial coordinate system, Z-up,
  right-handed.
- Shapes are placed relative to a selected coordinate system.
- All absolute placements are computed and stored as 4x4 transformation matrices.

### 3.3 Parameters and expressions

- Named scalar parameters supplied by the user.
- Shape dimensions (e.g. `C1.height`) are also usable as parameters.
- Expressions support: `+ - * /`, parentheses, `sqrt`, `sin`, `cos`, `tan`, `asin`,
  `acos`, `atan`. Angles are in **degrees**. Lengths are in **metres**.
- Conditionals are out of scope for now but the grammar must leave room for them.
- Unit handling is out of scope; the expression layer must be structured so units can be
  added later (see §7).
- Parameter values are themselves expressions and may reference other parameters.
- Cycles in the dependency graph must be detected and reported as errors, including cycles
  that cross models through overrides (D54).

### 3.4 Parametric evaluation

- Dimensions, transform components, etc. are stored symbolically, not as numbers.
- Numeric evaluation happens when needed: on model load and on each parameter change.
- On a numeric error (division by zero, domain error, negative radius), report the error
  and revert the change.
- Only affected nodes are re-evaluated (topological order over the dependency DAG).

### 3.5 Hierarchy and submodels

- A model may include another model as a subobject **by reference** (relative path). The
  path is relative to the folder of the container's file, never to the current working
  directory (D50). The same file may be included several times under different names; each
  instance is independent.
- The container holds a copy of the submodel's **regenerated geometry**, not its full
  symbolic model. The copy may differ from the original because of overrides.
- The container may override **parameters and shape dimensions** of the contained model, at
  any depth, with **expressions**, and selectively hide shapes at any depth (D53, D55). The
  storage (PR 71) and the evaluation (PR 76) are built; the commands are **Planned**.
- Overrides and hides affect only the copy inside the container, never the file on disk.
- Only values whose expressions are **pure numbers** in the file that defines them may be
  overridden: a parameter, or a shape dimension such as `foot.width` (D5, D55). The override
  itself is an expression of the container's scope: it may use the container's parameters
  and the values of its children (D53).
- Values that have dependents may still be overridden; dependents re-evaluate.
- **Overrides and hides reach any depth** (D55). A model may override a parameter or a
  dimension of a grandchild or a deeper descendant, and hide its shapes, with
  `set! foo.bar.baz.box1.height = param1`. An override applies to that one chain of instances,
  so the same file included twice stays independent. When several models override the same
  value, the one written in the **outermost** model wins (D55). Values may also be **read**
  through nested submodels (`a.b.height`, D52).
- **`set` on a name inside a submodel edits the model that name leads to**, and its names are
  resolved in that model, as if it were open in a window of its own (D56):
  `set foo.bar.baz.box1.height = 42` changes the file of `baz`, while
  `set! foo.bar.baz.box1.height = 42` changes only the container's override. `set` is built
  (PR 78, PR 79); `set!` is **Planned**.
- A child's own expressions refer only to names inside the child. Its values can still
  depend on its container, because an override replaces a child parameter with an expression
  written in the container. Cycles can therefore cross models; they are detected and
  reported (D54).
- A submodel whose file is missing or invalid stays in the container as **unresolved**; it is
  kept and saved, never dropped (D51).
- Changes on disk are tracked **per session** only (open documents). If a referenced file
  changes on disk, prompt the user to reload; never silently update and never overwrite.
- Live file watching / reload UX is deferred (see §14).

### 3.6 Interactivity

- Add/remove shapes, change parameters; changes reflect immediately in the display.
- Text commands, e.g. `box C1 size=(1,2,3) position=(0,0,0)`, `delete C1` (the language is
  described in §9.1). Expressions are allowed inline.
- GUI alternative: select a shape, edit parameters on-screen.
- User parameters can be driven by a slider.
- Built-in dimensions (e.g. height) can be edited by selecting the shape, then the dimension.
- Deleting a shape that others depend on: show the full transitive set of dependents and
  delete them only after confirmation. (Freeze-instead-of-delete is a nice-to-have.)
- Undo/redo covers all changes; per document, per session, no depth limit.
- Free camera: rotate/pan/zoom from any direction.

### 3.7 Appearance and attributes

- Shapes have color (`#rrggbb`) and opacity (0 to 1); both can be set from text commands.
- The model itself, its shapes and (later) its submodels may carry arbitrary attributes:
  (name, value) pairs. Values are always **text**; UltraSimple never interprets, evaluates
  or converts them. Names are free-form (not empty, no whitespace, no `=`) and are not
  namespaced; the name of a model attribute also cannot contain a dot. Attributes are
  stored, shown by `list` and edited with `attr` and `unattr` (D47, D49).

### 3.8 Persistence

- Storage format is JSON, file extension `.usm` (details in §8).
- Submodels are saved to their own files and referenced by relative path, never inlined.
- The JSON format is versioned (`format_version`); a file with a newer version is refused.
- Saving writes a temporary file and renames it, so a crash cannot corrupt a model.
- View state / UI layout may be saved in a separate config file (deferred).

### 3.9 Technical constraints

- C++ (target C++20), cross-platform: Linux, Windows, macOS.
- Compilers: gcc, clang, MSVC.
- Freely available, mature libraries only.
- Build system: CMake with **vcpkg** for dependencies (no `FetchContent` unless a package
  is unavailable in vcpkg).
- Target scale: up to ~100 primitive shapes in a hierarchy; full rebuild per edit is
  acceptable but incremental re-evaluation is preferred.
