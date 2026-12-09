#include "cmd/appearance.hpp"

#include <cctype>
#include <cstdlib>

namespace ultrasimple::cmd {

std::optional<std::string> normalize_color(std::string_view text) {
    if (text.size() != 7 || text[0] != '#') {
        return std::nullopt;
    }
    std::string result(text);
    for (std::size_t i = 1; i < result.size(); ++i) {
        const auto c = static_cast<unsigned char>(result[i]);
        if (std::isxdigit(c) == 0) {
            return std::nullopt;
        }
        result[i] = static_cast<char>(std::tolower(c));
    }
    return result;
}

std::optional<double> parse_opacity(std::string_view text) {
    const std::string copy(text);
    if (copy.empty()) {
        return std::nullopt;
    }
    char* end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    if (end == copy.c_str() || *end != '\0' || !(value >= 0.0 && value <= 1.0)) {
        return std::nullopt;
    }
    return value;
}

}  // namespace ultrasimple::cmd
