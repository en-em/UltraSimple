#include "core/expression_text.hpp"

#include <cctype>
#include <functional>
#include <optional>
#include <utility>

#include "core/qualified_name.hpp"
#include "expr/error.hpp"
#include "expr/lexer.hpp"

namespace ultrasimple::core {
namespace {

// What to do with the head of one reference. `replacement` empty means keep
// the text as written; `problem` non-empty means report it.
struct HeadOutcome {
    std::optional<std::string> replacement;
    std::string problem;
};

using HeadRewriter = std::function<HeadOutcome(const std::string& head)>;

RewriteResult rewrite(std::string_view text, const HeadRewriter& rewrite_head) {
    RewriteResult result{std::string(text), {}};

    std::vector<expr::Token> tokens;
    try {
        tokens = expr::tokenize(text);
    } catch (const expr::Error& error) {
        result.unresolved.emplace_back(error.what());
        return result;
    }

    struct Edit {
        std::size_t position;
        std::size_t length;
        std::string replacement;
    };
    std::vector<Edit> edits;

    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const expr::Token& token = tokens[i];
        if (token.type != expr::TokenType::Identifier) {
            continue;
        }
        const bool is_function_call =
            i + 1 < tokens.size() && tokens[i + 1].type == expr::TokenType::LParen;
        if (is_function_call) {
            continue;
        }

        const auto name = QualifiedName::parse(token.text);
        if (!name.has_value()) {
            result.unresolved.push_back("malformed reference '" + token.text + "'");
            continue;
        }

        HeadOutcome outcome = rewrite_head(std::string(name->head()));
        if (!outcome.problem.empty()) {
            result.unresolved.push_back(std::move(outcome.problem));
        }
        if (!outcome.replacement.has_value()) {
            continue;
        }
        std::string rewritten = std::move(*outcome.replacement);
        if (name->is_qualified()) {
            rewritten += "." + name->tail().to_string();
        }
        edits.push_back({token.position, token.text.size(), std::move(rewritten)});
    }

    for (auto it = edits.rbegin(); it != edits.rend(); ++it) {
        result.text.replace(it->position, it->length, it->replacement);
    }
    return result;
}

}  // namespace

bool is_plain_identifier(std::string_view name) {
    if (name.empty()) {
        return false;
    }
    const auto is_letter = [](char c) {
        return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_';
    };
    if (!is_letter(name.front())) {
        return false;
    }
    for (const char c : name) {
        if (!is_letter(c) && std::isdigit(static_cast<unsigned char>(c)) == 0) {
            return false;
        }
    }
    return true;
}

RewriteResult to_identity_form(const Document& document, std::string_view text) {
    return rewrite(text, [&document](const std::string& head) -> HeadOutcome {
        if (head.front() == '@') {
            return {};
        }
        const auto candidates = document.candidates_for(head);
        if (candidates.size() == 1) {
            return {"@" + candidates.front().str(), {}};
        }
        if (candidates.empty()) {
            return {std::nullopt, "unknown name '" + head + "'"};
        }
        return {std::nullopt, "ambiguous name '" + head + "'"};
    });
}

RewriteResult to_display_form(const Document& document, std::string_view text) {
    return rewrite(text, [&document](const std::string& head) -> HeadOutcome {
        if (head.front() != '@') {
            return {};
        }
        Uuid id;
        if (!Uuid::parse(std::string_view(head).substr(1), id)) {
            return {std::nullopt, "malformed UUID reference '" + head + "'"};
        }
        const NamedEntity* entity = document.entity(id);
        if (entity == nullptr) {
            return {std::nullopt, "'" + head + "' refers to a deleted or unknown entity"};
        }
        const std::string& name = entity->name();
        if (!is_plain_identifier(name)) {
            return {std::nullopt, "name '" + name + "' cannot be written in an expression"};
        }
        if (document.candidates_for(name).size() != 1) {
            return {std::nullopt, "name '" + name + "' is ambiguous"};
        }
        return {name, {}};
    });
}

}  // namespace ultrasimple::core
