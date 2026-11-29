#include "expr/ast.hpp"

#include <utility>

namespace ultrasimple::expr {

ExprPtr Expr::make_number(double value) {
    auto expr = std::make_unique<Expr>();
    expr->kind = Kind::Number;
    expr->number = value;
    return expr;
}

ExprPtr Expr::make_variable(std::string name) {
    auto expr = std::make_unique<Expr>();
    expr->kind = Kind::Variable;
    expr->name = std::move(name);
    return expr;
}

ExprPtr Expr::make_unary(char op, ExprPtr operand) {
    auto expr = std::make_unique<Expr>();
    expr->kind = Kind::Unary;
    expr->op = op;
    expr->lhs = std::move(operand);
    return expr;
}

ExprPtr Expr::make_binary(char op, ExprPtr left, ExprPtr right) {
    auto expr = std::make_unique<Expr>();
    expr->kind = Kind::Binary;
    expr->op = op;
    expr->lhs = std::move(left);
    expr->rhs = std::move(right);
    return expr;
}

ExprPtr Expr::make_call(std::string function, std::vector<ExprPtr> arguments) {
    auto expr = std::make_unique<Expr>();
    expr->kind = Kind::Call;
    expr->name = std::move(function);
    expr->args = std::move(arguments);
    return expr;
}

}  // namespace ultrasimple::expr
