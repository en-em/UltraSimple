# UltraSimple

A simple, parametric, hierarchical, interactive 3D model editor written in C++.

UltraSimple supports a small set of solid primitives placed relative to named
coordinate systems. Dimensions and transforms are symbolic expressions over
user-defined parameters, so models update automatically when parameters change.
Models can embed other models by reference, with local parameter overrides and
hidden shapes. There is no CSG: shapes may intersect but are never merged.

## Status

Early development. The expression engine and dependency graph are implemented
and tested; the document model and editor are not built yet.

## Requirements

- CMake 3.21 or newer
- A C++20 compiler (gcc, clang, or MSVC)
- vcpkg for dependency management

## Building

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

ng the memory space of another process, so it doesn't need to do libc initialization itself```sh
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
- CI builds Windows with MSVC, so this configuration is not exercised automatically.

### Tests

```sh
ctest --test-dir build --output-on-failure
```

## Dependencies

Managed with vcpkg in manifest mode. The `builtin-baseline` field in `vcpkg.json`
pins the port registry version; bump it deliberately, since changing it rebuilds
the port cache.

The graphical interface is optional at this stage and is disabled by default.
Enable it with `-DULTRASIMPLE_BUILD_UI=ON` once the UI milestone begins.

## Documentation

See [PROJECT.md](PROJECT.md) for the full specification, design decisions, and
current status.

## License

TBD.
