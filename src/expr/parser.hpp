#pragma once

#include <string_view>

#include "expr/ast.hpp"

namespace ultrasimple::expr {

ExprPtr parse(std::string_view source);

}  // namespace ultrasimple::expr
