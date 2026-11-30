#include <cmath>
#include <string>

#include "expr/error.hpp"
#include "expr/evaluator.hpp"
#include "expr/parser.hpp"
#include "test_framework.hpp"

using ultrasimple::expr::ErrorKind;
using ultrasimple::expr::evaluate;
using ultrasimple::expr::parse;

namespace {

double eval(const std::string& source) {
    const auto expression = parse(source);
    return evaluate(*expression, [](std::string_view name) -> double {
        if (name == "w") return 2.0;
        if (name == "h") return 3.0;
        throw ultrasimple::expr::Error(ErrorKind::UnknownIdentifier,
                                       "unknown identifier: " + std::string(name));
    });
}

}  // namespace

TEST(number_literal) { CHECK_NEAR(eval("42"), 42.0, 1e-12); }

TEST(decimal_literal) { CHECK_NEAR(eval("3.5"), 3.5, 1e-12); }

TEST(addition_and_multiplication_precedence) { CHECK_NEAR(eval("2 + 3 * 4"), 14.0, 1e-12); }

TEST(parentheses_override_precedence) { CHECK_NEAR(eval("(2 + 3) * 4"), 20.0, 1e-12); }

TEST(subtraction_is_left_associative) { CHECK_NEAR(eval("10 - 3 - 2"), 5.0, 1e-12); }

TEST(division) { CHECK_NEAR(eval("7 / 2"), 3.5, 1e-12); }

TEST(unary_minus) { CHECK_NEAR(eval("-3 + 5"), 2.0, 1e-12); }

TEST(variables) { CHECK_NEAR(eval("w * h"), 6.0, 1e-12); }

TEST(sqrt_function) { CHECK_NEAR(eval("sqrt(9)"), 3.0, 1e-12); }

TEST(sin_uses_degrees) { CHECK_NEAR(eval("sin(30)"), 0.5, 1e-12); }

TEST(cos_uses_degrees) { CHECK_NEAR(eval("cos(60)"), 0.5, 1e-12); }

TEST(tan_uses_degrees) { CHECK_NEAR(eval("tan(45)"), 1.0, 1e-12); }

TEST(asin_returns_degrees) { CHECK_NEAR(eval("asin(0.5)"), 30.0, 1e-12); }

TEST(acos_returns_degrees) { CHECK_NEAR(eval("acos(0.5)"), 60.0, 1e-12); }

TEST(atan_returns_degrees) { CHECK_NEAR(eval("atan(1)"), 45.0, 1e-12); }

TEST(nested_functions) { CHECK_NEAR(eval("sqrt(sin(30) * sin(30))"), 0.5, 1e-12); }

TEST(division_by_zero_is_reported) {
    CHECK_THROWS_KIND(eval("1 / 0"), ErrorKind::DivisionByZero);
}

TEST(sqrt_of_negative_is_reported) {
    CHECK_THROWS_KIND(eval("sqrt(-1)"), ErrorKind::Domain);
}

TEST(asin_out_of_range_is_reported) {
    CHECK_THROWS_KIND(eval("asin(2)"), ErrorKind::Domain);
}

TEST(unknown_variable_is_reported) {
    CHECK_THROWS_KIND(eval("q + 1"), ErrorKind::UnknownIdentifier);
}

TEST(unknown_function_is_reported) {
    CHECK_THROWS_KIND(parse("foo(1)"), ErrorKind::Parse);
}

TEST(missing_parenthesis_is_reported) {
    CHECK_THROWS_KIND(parse("(1 + 2"), ErrorKind::Parse);
}

TEST(trailing_input_is_reported) {
    CHECK_THROWS_KIND(parse("1 + 2 3"), ErrorKind::Parse);
}

TEST(double_period_in_identifier_is_reported) {
    CHECK_THROWS_KIND(parse("C1..height"), ErrorKind::Parse);
}

TEST(trailing_period_in_identifier_is_reported) {
    CHECK_THROWS_KIND(parse("C1."), ErrorKind::Parse);
}

TEST(qualified_identifier_is_accepted) {
    const auto expression = parse("C1.height");
    CHECK(expression->kind == ultrasimple::expr::Expr::Kind::Variable);
    CHECK(expression->name == "C1.height");
}

TEST(collects_variables) {
    const auto expression = parse("w * h + sqrt(w)");
    std::vector<std::string> variables;
    ultrasimple::expr::collect_variables(*expression, variables);
    CHECK(variables.size() == 3);
    CHECK(variables[0] == "w");
    CHECK(variables[1] == "h");
    CHECK(variables[2] == "w");
}
