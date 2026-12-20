#include "core/expression_text.hpp"

#include <cctype>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

#include "core/reference.hpp"
#include "expr/error.hpp"
#include "expr/lexer.hpp"

namespace ultrasimple::core {
namespace {

// What to do with one reference. `replacement` empty means keep the text as
// written; `problem` non-empty means report it.
struct PathOutcome {
    std::optional<std::string> replacement;  // the whole path, as it is to be written
    std::string problem;
};

using PathRewriter = std::function<PathOutcome(const Reference& reference)>;

RewriteResult rewrite(std::string_view text, const PathRewriter& rewrite_path) {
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

        const ReferenceParse parsed = Reference::parse(token.text);
        if (!parsed.reference.has_value()) {
            result.unresolved.push_back(parsed.error);
            continue;
        }

        PathOutcome outcome = rewrite_path(*parsed.reference);
        if (!outcome.problem.empty()) {
            result.unresolved.push_back(std::move(outcome.problem));
        }
        if (!outcome.replacement.has_value()) {
            continue;
        }
        edits.push_back({token.position, token.text.size(), std::move(*outcome.replacement)});
    }

    for (auto it = edits.rbegin(); it != edits.rend(); ++it) {
        result.text.replace(it->position, it->length, it->replacement);
    }
    return result;
}

std::string joined_path(const std::vector<std::string>& pieces) {
    std::string text;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (i != 0) {
            text.push_back('.');
        }
        text += pieces[i];
    }
    return text;
}

// Translates the segments of one path, one scope at a time: the head in
// `root`, and each segment after a submodel in the child that `source` loads.
// Segments after the first one that is not a submodel (a field) stay as
// written. `to_identity` picks the direction.
PathOutcome translate_path(const Document& root, ChildSource* root_source,
                           const Reference& reference, bool to_identity) {
    const Document* document = &root;
    ChildSource* children = root_source;
    std::shared_ptr<const Document> held_document;
    std::shared_ptr<ChildSource> held_source;
    std::string where;  // "" in the model itself, "leg" or "leg.foot" inside a child

    const auto fail = [&where](std::string problem) -> PathOutcome {
        if (!where.empty()) {
            problem = "in submodel '" + where + "': " + problem;
        }
        return {std::nullopt, std::move(problem)};
    };

    const std::vector<Reference::Segment>& segments = reference.segments();
    std::vector<std::string> pieces;
    std::size_t next = 0;
    while (next < segments.size()) {
        const Reference::Segment& segment = segments[next];
        std::optional<Uuid> target;
        std::string piece;

        if (to_identity) {
            if (segment.is_identity()) {
                target = segment.id;
                piece = segment.to_string();
            } else {
                const std::vector<Uuid> candidates = document->candidates_for(segment.name);
                if (candidates.empty()) {
                    return fail("unknown name '" + segment.name + "'");
                }
                if (candidates.size() > 1) {
                    return fail("ambiguous name '" + segment.name + "'");
                }
                target = candidates.front();
                piece = "@" + candidates.front().str();
            }
        } else if (!segment.is_identity()) {
            const std::vector<Uuid> candidates = document->candidates_for(segment.name);
            if (candidates.size() == 1) {
                target = candidates.front();
            }
            piece = segment.name;
        } else {
            const NamedEntity* entity = document->entity(segment.id);
            if (entity == nullptr) {
                return fail("a reference refers to a deleted or unknown entity");
            }
            const std::string& name = entity->name();
            if (!is_plain_identifier(name)) {
                return fail("name '" + name + "' cannot be written in an expression");
            }
            if (document->candidates_for(name).size() != 1) {
                return fail("name '" + name + "' is ambiguous");
            }
            target = segment.id;
            piece = name;
        }

        pieces.push_back(std::move(piece));
        ++next;
        if (next == segments.size() || !target.has_value()) {
            break;
        }
        const Submodel* instance = document->submodel(*target);
        if (instance == nullptr || children == nullptr) {
            break;
        }

        LoadedChild loaded = children->load(*instance);
        if (!loaded.ok()) {
            return fail("submodel '" + instance->name() + "' is unresolved (" + loaded.problem +
                        ")");
        }
        where = where.empty() ? instance->name() : where + "." + instance->name();
        held_document = loaded.document;
        held_source = loaded.source;
        document = held_document.get();
        children = held_source.get();
    }
    for (; next < segments.size(); ++next) {
        pieces.push_back(segments[next].to_string());
    }
    return {joined_path(pieces), {}};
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

RewriteResult to_identity_form(const Document& document, std::string_view text,
                               ChildSource* children) {
    return rewrite(text, [&](const Reference& reference) {
        return translate_path(document, children, reference, true);
    });
}

RewriteResult to_display_form(const Document& document, std::string_view text,
                              ChildSource* children) {
    return rewrite(text, [&](const Reference& reference) {
        return translate_path(document, children, reference, false);
    });
}

}  // namespace ultrasimple::core
