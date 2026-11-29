# UltraSimple

A simple, parametric, hierarchical, interactive 3D model editor written in C++.

UltraSimple supports a small set of solid primitives placed relative to named
coordinate systems. Dimensions and transforms are symbolic expressions over
user-defined parameters, so models update automatically when parameters change.
Models can embed other models by reference, with local parameter overrides and
hidden shapes. There is no CSG: shapes may intersect but are never merged.

## Status

Early development. The repository currently contains the build skeleton and the
project specification; no editor functionality is implemented yet.

## Requirements

- CMake 3.21 or newer
- A C++20 compiler (gcc, clang, or MSVC)
- vcpkg for dependency management

## Building

```sh
cmake -B build -S . \
  -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```

The graphical interface is optional at this stage and is disabled by default.
Enable it with `-DULTRASIMPLE_BUILD_UI=ON` once the UI milestone begins.

## Documentation

See [PROJECT.md](PROJECT.md) for the full specification, design decisions, and
current status.

## License

TBD.
