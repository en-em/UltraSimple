#pragma once

#include <string_view>

namespace ultrasimple::core {

// True if `text` is an expression that has no references: a number, a sign, the
// four operations, parentheses and function calls over those, such as `3`, `-3`,
// `2*3` or `sqrt(4)`. A name, a dotted path or an `@` reference makes it
// impure, and so does text that does not parse. Only a pure parameter of a
// child can be overridden by its container (D5).
[[nodiscard]] bool is_pure_expression(std::string_view text);

}  // namespace ultrasimple::core
