#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "cmd/name_generator.hpp"

namespace ultrasimple::cmd {

// The file is unreadable or is not a JSON object.
class ConfigError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

struct Config {
    NamePrefixes name_prefixes;
    std::vector<std::string> warnings;  // problems that were ignored
};

// Parses config text:
//
//   { "name_prefixes": { "box": "B", "cs": "frame", "param": "p" } }
//
// Every key is optional. A prefix that is not a plain identifier, a value that
// is not a string and an unknown key are ignored, each with a warning.
// Throws ConfigError if the text is not a JSON object.
[[nodiscard]] Config parse_config(std::string_view json_text);

// Per-user config file: %APPDATA%/UltraSimple/config.json on Windows,
// ~/Library/Application Support/UltraSimple/config.json on macOS, otherwise
// $XDG_CONFIG_HOME or ~/.config, then ultrasimple/config.json. Empty if the
// location cannot be determined.
[[nodiscard]] std::filesystem::path default_config_path();

// Reads and parses a config file. A missing file gives the defaults unless
// `must_exist` is set (for a path given explicitly on the command line).
// Throws ConfigError if the file exists but cannot be read or parsed.
[[nodiscard]] Config load_config(const std::filesystem::path& path, bool must_exist);

}  // namespace ultrasimple::cmd
