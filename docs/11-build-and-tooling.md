## 11. Build and tooling

- CMake, C++20, warnings-as-errors in CI.
- Dependencies via **vcpkg** (manifest mode). No `FetchContent` unless a package is
  unavailable in vcpkg.
- In use: nlohmann/json, GLM. Planned: Dear ImGui, GLFW, GLAD.
- CI: **GitHub Actions** matrix for Linux, Windows and macOS.
- Tests use a small header-only framework (`tests/test_framework.hpp`: `TEST`, `CHECK`,
  `CHECK_NEAR`).
- Libraries: `ultrasimple_expr`, `ultrasimple_core`, `ultrasimple_io`, `ultrasimple_cmd`
  (parser, attribute syntax, names and submodel paths, no model dependency),
  `ultrasimple_session` (session, config, appearance, submodel checks) and `ultrasimple_app`;
  the `ultrasimple` executable and `ultrasimple_tests` link `ultrasimple_app`.

### 11.1 Command line

```
ultrasimple [--config <file>] <command>

ultrasimple new <file.usm>             create an empty model (never overwrites)
ultrasimple check <file.usm>           load, evaluate, print parameters and shape dimensions
ultrasimple edit <file.usm>            edit interactively (commands of section 9.1)
ultrasimple run <file.usm> <script>    apply a script; stops at the first error
ultrasimple version | help
```

Exit status: 0 ok, 1 usage or file error, 2 invalid model file, 3 model does not evaluate,
4 a script command failed. `edit` and `run` refuse a model file that does not exist; `new`
creates it.
