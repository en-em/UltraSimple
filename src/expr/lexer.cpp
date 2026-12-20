#include "expr/lexer.hpp"

#include <cctype>
#include <cstdlib>
#include <string>

#include "expr/error.hpp"

namespace ultrasimple::expr {
namespace {

bool is_digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

bool is_ident_start(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool is_ident_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '.';
}

// Moves `i` past the rest of an identifier. After a '.', an '@' starts another
// identity segment, as in "@<submodel>.@<parameter>".
void skip_identifier(std::string_view source, std::size_t& i) {
    while (i < source.size()) {
        const char c = source[i];
        if (is_ident_char(c) || (c == '@' && i > 0 && source[i - 1] == '.')) {
            ++i;
        } else {
            break;
        }
    }
}

void validate_identifier(const std::string& text, std::size_t position) {
    if (text.find("..") != std::string::npos || text.back() == '.') {
        throw Error(ErrorKind::Parse,
                    "malformed identifier '" + text + "' at position " +
                        std::to_string(position));
    }
}

}  // namespace

std::vector<Token> tokenize(std::string_view source) {
    std::vector<Token> tokens;
    std::size_t i = 0;

    while (i < source.size()) {
        const char c = source[i];

        if (std::isspace(static_cast<unsigned char>(c)) != 0) {
            ++i;
            continue;
        }

        if (is_digit(c) || (c == '.' && i + 1 < source.size() && is_digit(source[i + 1]))) {
            const std::size_t start = i;
            while (i < source.size() && is_digit(source[i])) ++i;
            if (i < source.size() && source[i] == '.') {
                ++i;
                while (i < source.size() && is_digit(source[i])) ++i;
            }
            if (i < source.size() && (source[i] == 'e' || source[i] == 'E')) {
                const std::size_t exponent = i;
                ++i;
                if (i < source.size() && (source[i] == '+' || source[i] == '-')) ++i;
                if (i < source.size() && is_digit(source[i])) {
                    while (i < source.size() && is_digit(source[i])) ++i;
                } else {
                    i = exponent;
                }
            }
            std::string text(source.substr(start, i - start));
            const double value = std::strtod(text.c_str(), nullptr);
            tokens.push_back({TokenType::Number, std::move(text), value, start});
            continue;
        }

        // "@<uuid>" (optionally followed by ".field" or ".@<uuid>" segments)
        // refers to an entity by identity. The '@' is required because a UUID
        // may start with a digit.
        if (c == '@') {
            const std::size_t start = i;
            ++i;
            skip_identifier(source, i);
            std::string text(source.substr(start, i - start));
            if (text.size() < 2) {
                throw Error(ErrorKind::Parse,
                            "empty UUID reference at position " + std::to_string(start));
            }
            validate_identifier(text, start);
            tokens.push_back({TokenType::Identifier, std::move(text), 0.0, start});
            continue;
        }

        if (is_ident_start(c)) {
            const std::size_t start = i;
            skip_identifier(source, i);
            std::string text(source.substr(start, i - start));
            validate_identifier(text, start);
            tokens.push_back({TokenType::Identifier, std::move(text), 0.0, start});
            continue;
        }

        TokenType type{};
        switch (c) {
            case '+': type = TokenType::Plus; break;
            case '-': type = TokenType::Minus; break;
            case '*': type = TokenType::Star; break;
            case '/': type = TokenType::Slash; break;
            case '(': type = TokenType::LParen; break;
            case ')': type = TokenType::RParen; break;
            case ',': type = TokenType::Comma; break;
            default:
                throw Error(ErrorKind::Parse,
                            "unexpected character '" + std::string(1, c) + "' at position " +
                                std::to_string(i));
        }
        tokens.push_back({type, std::string(1, c), 0.0, i});
        ++i;
    }

    tokens.push_back({TokenType::End, "", 0.0, source.size()});
    return tokens;
}

}  // namespace ultrasimple::expr
