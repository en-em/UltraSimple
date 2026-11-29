#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "expr/ast.hpp"

namespace ultrasimple::expr {

using VariableResolver = std::function<double(std::string_view)>;

double evaluate(const Expr& expression, const VariableResolver& resolve);

void collect_variables(const Expr& expression, std::vector<std::string>& out);

}  // namespace ultrasimple::expr
