# UltraSimple

A simple, parametric, hierarchical, interactive 3D model editor written in C++.

UltraSimple supports a small set of solid primitives placed relative to named
coordinate systems. Dimensions and transforms are symbolic expressions over
user-defined parameters, so models update automatically when parameters change.
Models can embed other models by reference, with local parameter overrides and
hidden shapes. There is no CSG: shapes may intersect but are never merged.

## Status

Early development. Models can be created, edited with text commands (with
undo/redo), saved, loaded and evaluated from the command line. Boxes, coordinate
systems, free-form text attributes (on the model and on shapes) and submodels
(other models included by reference) are supported so far. `ultrasimple view`
opens a window that draws the boxes of a model and of its submodels. Parameters can be
pinned (`pin`), and the window then shows a bar at the top right with a slider and a field
for each pinned parameter of the model being edited. The other primitives and editing
shapes with the mouse are not built yet.

## Requirements

- CMake 3.21 or newer
- A C++20 compiler (gcc, clang, or MSVC)
- vcpkg for dependency management
- On Linux, the X11 and OpenGL development packages that GLFW needs, for example
  `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

## Building

The window is part of the default build. Add `-DULTRASIMPLE_BUILD_UI=OFF` to build
only the command-line tool, for example on a machine without a display or OpenGL.

### Generic (Linux, macOS, MSVC)

```sh
cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```

### MSYS2 / MinGW-w64 on Windows

Run from the **mingw64** shell. The generator, compiler, and triplets must all be
pinned, otherwise CMake may fail to find Ninja, fail to pick a compiler, or use an
MSVC-built GLFW that the MinGW linker cannot consume.

```sh
cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
  -G "Ninja" \
  -DCMAKE_MAKE_PROGRAM="c:/msys64/mingw64/bin/ninja.exe" \
  -DCMAKE_C_COMPILER=gcc \
  -DCMAKE_CXX_COMPILER=g++ \
  -DVCPKG_TARGET_TRIPLET=x64-mingw-dynamic \
  -DVCPKG_HOST_TRIPLET=x64-mingw-dynamic
```

Notes for the MinGW build:

- Use `x64-mingw-dynamic`, not `x64-windows` (which is MSVC) and not
  `x64-mingw-static` (static libraries complicate linking against GLFW and Dear ImGui).
- At runtime the MinGW runtime DLLs must be available beside the executable or on
  `PATH`: `libstdc++-6.dll`, `libgcc_s_seh-1.dll`, `libwinpthread-1.dll`.
- CI builds this configuration too, with the window included.

### Tests

```sh
ctest --test-dir build --output-on-failure
```

The tests never open a window.

## Using the command-line tool

```sh
ultrasimple new table.usm        # create an empty model
ultrasimple edit table.usm       # edit it interactively
ultrasimple run table.usm build.txt   # apply a script of commands
ultrasimple check table.usm      # load, evaluate and summarise
ultrasimple view table.usm       # show it in a window
```

An interactive session:

```
> param w = 2
> box top size=(w, 1, 0.1) color=#8b5a2b
> attr title = Kitchen table
> attr top.material = oak
> cs lifted shift=(0, 0, 0.7)
> sub leg in=lifted
> pin w slider min=0 max=10
> list
> save
> quit
```

`edit` and `run` use the same commands: `param`, `box`, `cs`, `sub`, `set`, `attr`, `unattr`,
`rename`, `delete`, `move`, `use`, `pin`, `unpin`, `list`, `undo`, `redo`, `save`, `quit` and
`help`. `pin name [slider|field|both] [min=n] [max=n] [step=n]` marks a parameter for the bar
in the window; `unpin name` removes it. Nothing is written to disk until `save`. A script stops at
the first error and reports its line number. Deleting something that others depend on asks first in `edit`, and
needs `delete <name> force` in a script. Attributes are free-form text that UltraSimple
stores but never interprets: `attr key = value` sets one on the model and
`attr shape.key = value` sets one on a shape. `sub name [path] [in=cs]` includes another
model by reference; the path defaults to `name.usm` and is relative to the folder of the
model file, not to the current directory. See PROJECT.md for the full language.

Automatic names (`box1`, `CS1`, `param1`) can be changed with a `config.json` in the
per-user config directory, or with `--config <file>`.

## Dependencies

Managed with vcpkg in manifest mode. The `builtin-baseline` field in `vcpkg.json`
pins the port registry version; bump it deliberately, since changing it rebuilds
the port cache.

## Documentation

See [PROJECT.md](PROJECT.md) for the full specification, design decisions, and
current status.

## License

UltraSimple is released under the [MIT License](LICENSE).

Parts of this project were written with the help of AI tools. Whether AI-generated
material is protected by copyright depends on the jurisdiction. In some, including the
United States, material without sufficient human authorship may not be protected and may
be in the public domain. The MIT License applies to the extent copyright exists in this
work. This note does not change the license terms.
