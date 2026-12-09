#include "cmd/name_generator.hpp"

#include <cctype>

namespace ultrasimple::cmd {

bool is_identifier(std::string_view text) {
    if (text.empty()) {
        return false;
    }
    const auto first = static_cast<unsigned char>(text.front());
    if (std::isalpha(first) == 0 && first != '_') {
        return false;
    }
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u) == 0 && u != '_') {
            return false;
        }
    }
    return true;
}

const std::string& NamePrefixes::for_kind(NameKind kind) const noexcept {
    switch (kind) {
        case NameKind::Box: return box;
        case NameKind::CoordinateSystem: return coordinate_system;
        case NameKind::Parameter: return parameter;
    }
    return box;
}

bool is_valid_prefix(std::string_view prefix) { return is_identifier(prefix); }

std::string generate_name(std::string_view prefix,
                          const std::function<bool(std::string_view)>& is_taken) {
    for (unsigned long long number = 1;; ++number) {
        std::string candidate(prefix);
        candidate += std::to_string(number);
        if (!is_taken(candidate)) {
            return candidate;
        }
    }
}

std::string generate_name(const NamePrefixes& prefixes, NameKind kind,
                          const std::function<bool(std::string_view)>& is_taken) {
    return generate_name(prefixes.for_kind(kind), is_taken);
}

}  // namespace ultrasimple::cmd
