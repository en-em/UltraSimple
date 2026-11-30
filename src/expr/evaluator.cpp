#include "expr/evaluator.hpp"

#include <cmath>
#include <numbers>
#include <string>

#include "expr/error.hpp"

namespace ultrasimple::expr {
namespace {

constexpr double kPi = std::numbers::pi;

double to_radians(double degrees) { return degrees * kPi / 180.0; }

double to_degrees(double radians) { return radians * 180.0 / kPi; }

double evaluate_call(const Expr& expression, const VariableResolver& resolve) {
    const double argument = evaluate(*expression.args.front(), resolve);

    if (expression.name == "sqrt") {
        if (argument < 0.0) {
            throw Error(ErrorKind::Domain, "sqrt of a negative value");
        }
        return std::sqrt(argument);
    }
    if (expression.name == "sin") return std::sin(to_radians(argument));
    if (expression.name == "cos") return std::cos(to_radians(argument));
    if (expression.name == "tan") return std::tan(to_radians(argument));

    if (expression.name == "asin" || expression.name == "acos") {
        if (argument < -1.0 || argument > 1.0) {
            throw Error(ErrorKind::Domain, expression.name + " argument outside [-1, 1]");
        }
        return expression.name == "asin" ? to_degrees(std::asin(argument))
                                         : to_degrees(std::acos(argument));
    }
    if (expression.name == "atan") return to_degrees(std::atan(argument));

    throw Error(ErrorKind::Parse, "unknown function '" + expression.name + "'");
}

}  // namespace

double evaluate(const Expr& expression, const VariableResolver& resolve) {
    switch (expression.kind) {
        case Expr::Kind::Number:
            return expression.number;

        case Expr::Kind::Variable:
            return resolve(expression.name);

        case Expr::Kind::Unary: {
            const double value = evaluate(*expression.lhs, resolve);
            return expression.op == '-' ? -value : value;
        }

        case Expr::Kind::Binary: {
            const double left = evaluate(*expression.lhs, resolve);
            const double right = evaluate(*expression.rhs, resolve);
            switch (expression.op) {
                case '+': return left + right;
                case '-': return left - right;
                case '*': return left * right;
                case '/':
                    if (right == 0.0) {
                        throw Error(ErrorKind::DivisionByZero, "division by zero");
                    }
                    return left / right;
                default:
                    throw Error(ErrorKind::Parse, "unknown binary operator");
            }
        }

        case Expr::Kind::Call:
            return evaluate_call(expression, resolve);
    }
    throw Error(ErrorKind::Parse, "invalid expression");
}

void collect_variables(const Expr& expression, std::vector<std::string>& out) {
    switch (expression.kind) {
        case Expr::Kind::Number:
            return;
        case Expr::Kind::Variable:
            out.push_back(expression.name);
            return;
        case Expr::Kind::Unary:
            collect_variables(*expression.lhs, out);
            return;
        case Expr::Kind::Binary:
            collect_variables(*expression.lhs, out);
            collect_variables(*expression.rhs, out);
            return;
        case Expr::Kind::Call:
            for (const auto& argument : expression.args) {
                collect_variables(*argument, out);
            }
            return;
    }
}

}  // namespace ultrasimple::expr
