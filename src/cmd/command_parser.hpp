#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "cmd/command.hpp"

namespace ultrasimple::cmd {

// Result of parsing one line. A blank line or a "//" comment gives neither a
// command nor an error.
struct ParseOutcome {
    std::optional<Command> command;
    std::string error;  // empty on success

    [[nodiscard]] bool ok() const noexcept { return error.empty(); }
    [[nodiscard]] bool blank() const noexcept { return ok() && !command.has_value(); }
};

// Parses one line of the command language. Never throws. Syntax only: names are
// not looked up and expressions are not evaluated here.
//
//   param [name] = expression
//   box [name] [size=(w, h, d)] [position=(x, y, z)] [in=cs] [color=#rrggbb] [opacity=0..1]
//   cs [name] [parent=cs] [identity | shift=(x, y, z) rotate=(rx, ry, rz)]
//   set target = expression | (e1, e2, e3)
//   rename old new
//   delete name [force]
//   move shape to cs
//   use cs
//   list | undo | redo | save | quit | help
//
// Names are plain identifiers (letters, digits and '_', not starting with a
// digit). A line whose first non-blank characters are "//" is a comment.
[[nodiscard]] ParseOutcome parse_line(std::string_view line);

}  // namespace ultrasimple::cmd
