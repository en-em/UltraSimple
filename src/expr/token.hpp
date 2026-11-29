#pragma once

#include <cstddef>
#include <string>

namespace ultrasimple::expr {

enum class TokenType {
    Number,
    Identifier,
    Plus,
    Minus,
    Star,
    Slash,
    LParen,
    RParen,
    Comma,
    End,
};

struct Token {
    TokenType type{TokenType::End};
    std::string text;
    double number{0.0};
    std::size_t position{0};
};

}  // namespace ultrasimple::expr
