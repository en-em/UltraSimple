#pragma once

#include <string_view>
#include <vector>

#include "expr/token.hpp"

namespace ultrasimple::expr {

std::vector<Token> tokenize(std::string_view source);

}  // namespace ultrasimple::expr
