#include "core/parameter.hpp"

#include <string_view>

#include "expr/parser.hpp"

namespace ultrasimple::core {

bool Parameter::is_numeric_literal() const noexcept {
    try {
        const auto expression = parse();
        return expression->kind == expr::Expr::Kind::Number;
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace ultrasimple::core
