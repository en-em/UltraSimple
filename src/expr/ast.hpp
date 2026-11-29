#pragma once

#include <memory>
#include <string>
#include <vector>

namespace ultrasimple::expr {

struct Expr;
using ExprPtr = std::unique_ptr<Expr>;

struct Expr {
    enum class Kind { Number, Variable, Unary, Binary, Call };

    Kind kind{Kind::Number};
    double number{0.0};
    std::string name;
    char op{0};
    ExprPtr lhs;
    ExprPtr rhs;
    std::vector<ExprPtr> args;

    static ExprPtr make_number(double value);
    static ExprPtr make_variable(std::string name);
    static ExprPtr make_unary(char op, ExprPtr operand);
    static ExprPtr make_binary(char op, ExprPtr left, ExprPtr right);
    static ExprPtr make_call(std::string function, std::vector<ExprPtr> arguments);
};

}  // namespace ultrasimple::expr
