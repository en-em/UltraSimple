#pragma once

#include <iosfwd>
#include <string>
#include <vector>

namespace ultrasimple::app {

inline constexpr int kExitOk = 0;
inline constexpr int kExitUsage = 1;        // bad arguments, or a file cannot be read or written
inline constexpr int kExitInvalidFile = 2;  // the file is not a valid model
inline constexpr int kExitEvaluation = 3;   // the model loads but does not evaluate
inline constexpr int kExitScript = 4;       // 'run': a command in the script failed

// True when this build can open a window (built with ULTRASIMPLE_BUILD_UI=ON).
[[nodiscard]] bool has_graphical_interface() noexcept;

// Runs one command-line invocation. `args` excludes the program name.
// Normal output goes to `out`, errors and diagnostics to `err`. `in` is where
// 'edit' reads its commands from.
int run_cli(const std::vector<std::string>& args, std::istream& in, std::ostream& out,
            std::ostream& err);

// Same, reading commands from standard input.
int run_cli(const std::vector<std::string>& args, std::ostream& out, std::ostream& err);

}  // namespace ultrasimple::app
