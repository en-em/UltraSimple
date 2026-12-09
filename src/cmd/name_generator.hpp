#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace ultrasimple::cmd {

// True for a plain identifier: a letter or '_' followed by letters, digits or '_'.
[[nodiscard]] bool is_identifier(std::string_view text);

enum class NameKind { Box, CoordinateSystem, Parameter };

// Prefixes for automatically generated names. These are the built-in defaults;
// a config file may override them.
struct NamePrefixes {
    std::string box{"box"};
    std::string coordinate_system{"CS"};
    std::string parameter{"param"};

    [[nodiscard]] const std::string& for_kind(NameKind kind) const noexcept;
    bool operator==(const NamePrefixes&) const = default;
};

// A usable prefix is a plain identifier.
[[nodiscard]] bool is_valid_prefix(std::string_view prefix);

// Returns prefix + N for the lowest N >= 1 that is not taken.
[[nodiscard]] std::string generate_name(std::string_view prefix,
                                        const std::function<bool(std::string_view)>& is_taken);

[[nodiscard]] std::string generate_name(const NamePrefixes& prefixes, NameKind kind,
                                        const std::function<bool(std::string_view)>& is_taken);

}  // namespace ultrasimple::cmd
