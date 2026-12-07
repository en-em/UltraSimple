#include "core/qualified_name.hpp"

namespace ultrasimple::core {

std::optional<QualifiedName> QualifiedName::parse(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }

    QualifiedName result;
    std::size_t start = 0;
    for (;;) {
        const std::size_t separator = text.find('.', start);
        const std::size_t end = separator == std::string_view::npos ? text.size() : separator;
        if (end == start) {
            return std::nullopt;
        }
        result.components_.emplace_back(text.substr(start, end - start));
        if (separator == std::string_view::npos) {
            return result;
        }
        start = separator + 1;
    }
}

QualifiedName QualifiedName::tail() const {
    QualifiedName result;
    if (components_.size() > 1) {
        result.components_.assign(components_.begin() + 1, components_.end());
    }
    return result;
}

std::string QualifiedName::to_string() const {
    std::string text;
    for (std::size_t i = 0; i < components_.size(); ++i) {
        if (i != 0) {
            text.push_back('.');
        }
        text += components_[i];
    }
    return text;
}

}  // namespace ultrasimple::core
