#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "core/child_source.hpp"
#include "core/document.hpp"

namespace ultrasimple::core {

// Result of rewriting the entity references inside an expression's text.
// Spacing and everything that is not a reference stays exactly as written.
struct RewriteResult {
    std::string text;
    // References that were left as written, each with the reason. Also holds
    // the error if the text could not be tokenised, in which case `text` is
    // the input unchanged.
    std::vector<std::string> unresolved;

    [[nodiscard]] bool complete() const noexcept { return unresolved.empty(); }
};

// Replaces names by identity references: "w * C1.height" becomes
// "@<uuid-of-w> * @<uuid-of-C1>.height". References that are already in
// identity form are kept. A name that is unknown or ambiguous stays as
// written and is reported in `unresolved`. Never throws.
//
// A path that goes into a submodel ("leg.foot.width") is translated segment by
// segment: after a submodel, the next segment is looked up in the child model,
// which `children` loads. Without `children` only the head is translated and the
// rest is left as written. A submodel that cannot be loaded is reported. Field
// names such as "width" are text and stay as written.
[[nodiscard]] RewriteResult to_identity_form(const Document& document, std::string_view text,
                                             ChildSource* children = nullptr);

// The reverse, for showing an expression to the user: identity references
// become the current names of their entities, also inside submodels. A
// reference whose entity no longer exists, or whose name is ambiguous or cannot
// be written as a plain identifier, stays in identity form and is reported in
// `unresolved`.
[[nodiscard]] RewriteResult to_display_form(const Document& document, std::string_view text,
                                            ChildSource* children = nullptr);

// True if `name` can be written in an expression: a letter or '_' followed
// by letters, digits or '_'. (Names are otherwise free-form.)
[[nodiscard]] bool is_plain_identifier(std::string_view name);

}  // namespace ultrasimple::core
