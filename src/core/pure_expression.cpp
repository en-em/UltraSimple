#include "core/pure_expression.hpp"

#include <exception>

#include "expr/ast.hpp"
#include "expr/parser.hpp"

namespace ultrasimple::core {
namespace {

bool has_reference(const expr::Expr* node) {
    if (node == nullptr) {
        return false;
    }
    if (node->kind == expr::Expr::Kind::Variable) {
        return true;
    }
    if (has_reference(node->lhs.get()) || has_reference(node->rhs.get())) {
        return true;
    }
    for (const expr::ExprPtr& argument : node->args) {
        if (has_reference(argument.get())) {
            return true;
        }
    }
    return false;
}

}  // namespace

bool is_pure_expression(std::string_view text) {
    try {
        const expr::ExprPtr tree = expr::parse(text);
        if (tree == nullptr) {
            return false;
        }
        return !has_reference(tree.get());
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace ultrasimple::core
