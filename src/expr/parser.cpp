#include "expr/parser.hpp"

#include <string>
#include <utility>
#include <vector>

#include "expr/error.hpp"
#include "expr/lexer.hpp"
#include "expr/token.hpp"

namespace ultrasimple::expr {
namespace {

bool is_known_function(const std::string& name) {
    return name == "sqrt" || name == "sin" || name == "cos" || name == "tan" ||
           name == "asin" || name == "acos" || name == "atan";
}

class Parser {
public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

    ExprPtr parse() {
        auto expression = parse_expression();
        if (!check(TokenType::End)) {
            throw Error(ErrorKind::Parse,
                        "unexpected token '" + peek().text + "' at position " +
                            std::to_string(peek().position));
        }
        return expression;
    }

private:
    const Token& peek() const { return tokens_[position_]; }

    const Token& advance() { return tokens_[position_++]; }

    bool check(TokenType type) const { return peek().type == type; }

    const Token& expect(TokenType type, const char* what) {
        if (!check(type)) {
            throw Error(ErrorKind::Parse,
                        std::string("expected ") + what + " at position " +
                            std::to_string(peek().position));
        }
        return advance();
    }

    ExprPtr parse_expression() {
        auto left = parse_term();
        while (check(TokenType::Plus) || check(TokenType::Minus)) {
            const char op = advance().type == TokenType::Plus ? '+' : '-';
            left = Expr::make_binary(op, std::move(left), parse_term());
        }
        return left;
    }

    ExprPtr parse_term() {
        auto left = parse_unary();
        while (check(TokenType::Star) || check(TokenType::Slash)) {
            const char op = advance().type == TokenType::Star ? '*' : '/';
            left = Expr::make_binary(op, std::move(left), parse_unary());
        }
        return left;
    }

    ExprPtr parse_unary() {
        if (check(TokenType::Minus)) {
            advance();
            return Expr::make_unary('-', parse_unary());
        }
        if (check(TokenType::Plus)) {
            advance();
            return parse_unary();
        }
        return parse_primary();
    }

    ExprPtr parse_primary() {
        if (check(TokenType::Number)) {
            return Expr::make_number(advance().number);
        }

        if (check(TokenType::Identifier)) {
            const Token identifier = advance();
            if (check(TokenType::LParen)) {
                if (!is_known_function(identifier.text)) {
                    throw Error(ErrorKind::Parse,
                                "unknown function '" + identifier.text + "' at position " +
                                    std::to_string(identifier.position));
                }
                advance();
                std::vector<ExprPtr> arguments;
                if (!check(TokenType::RParen)) {
                    arguments.push_back(parse_expression());
                    while (check(TokenType::Comma)) {
                        advance();
                        arguments.push_back(parse_expression());
                    }
                }
                expect(TokenType::RParen, "')'");
                if (arguments.size() != 1) {
                    throw Error(ErrorKind::Parse,
                                "function '" + identifier.text + "' expects 1 argument");
                }
                return Expr::make_call(identifier.text, std::move(arguments));
            }
            return Expr::make_variable(identifier.text);
        }

        if (check(TokenType::LParen)) {
            advance();
            auto expression = parse_expression();
            expect(TokenType::RParen, "')'");
            return expression;
        }

        throw Error(ErrorKind::Parse,
                    "unexpected token '" + peek().text + "' at position " +
                        std::to_string(peek().position));
    }

    std::vector<Token> tokens_;
    std::size_t position_{0};
};

}  // namespace

ExprPtr parse(std::string_view source) {
    return Parser(tokenize(source)).parse();
}

}  // namespace ultrasimple::expr
