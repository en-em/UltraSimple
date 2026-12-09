#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace ultrasimple::cmd {

// "#rrggbb" in any letter case becomes lower case; anything else gives nullopt.
[[nodiscard]] std::optional<std::string> normalize_color(std::string_view text);

// A number from 0 to 1 inclusive; anything else gives nullopt.
[[nodiscard]] std::optional<double> parse_opacity(std::string_view text);

}  // namespace ultrasimple::cmd
