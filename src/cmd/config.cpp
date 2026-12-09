#include "cmd/config.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace ultrasimple::cmd {
namespace {

std::filesystem::path environment_path(const char* name) {
    const char* value = std::getenv(name);
    return (value == nullptr || *value == '\0') ? std::filesystem::path() : std::filesystem::path(value);
}

}  // namespace

Config parse_config(std::string_view json_text) {
    const std::string text(json_text);
    const nlohmann::json root = nlohmann::json::parse(text, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        throw ConfigError("the config file must contain a JSON object");
    }

    Config config;
    for (const auto& section : root.items()) {
        if (section.key() != "name_prefixes") {
            config.warnings.push_back("unknown setting '" + section.key() + "' ignored");
            continue;
        }
        if (!section.value().is_object()) {
            config.warnings.push_back("name_prefixes must be an object; ignored");
            continue;
        }
        for (const auto& entry : section.value().items()) {
            std::string* target = nullptr;
            if (entry.key() == "box") {
                target = &config.name_prefixes.box;
            } else if (entry.key() == "cs") {
                target = &config.name_prefixes.coordinate_system;
            } else if (entry.key() == "param") {
                target = &config.name_prefixes.parameter;
            } else {
                config.warnings.push_back("unknown name prefix '" + entry.key() +
                                          "' ignored (expected box, cs or param)");
                continue;
            }
            if (!entry.value().is_string()) {
                config.warnings.push_back("name_prefixes." + entry.key() +
                                          " must be a string; using the default");
                continue;
            }
            const std::string prefix = entry.value().get<std::string>();
            if (!is_valid_prefix(prefix)) {
                config.warnings.push_back(
                    "name_prefixes." + entry.key() + ": '" + prefix +
                    "' is not a valid prefix (letters, digits and _, not starting with a digit); "
                    "using the default");
                continue;
            }
            *target = prefix;
        }
    }
    return config;
}

std::filesystem::path default_config_path() {
#if defined(_WIN32)
    const std::filesystem::path base = environment_path("APPDATA");
    if (base.empty()) {
        return {};
    }
    return base / "UltraSimple" / "config.json";
#elif defined(__APPLE__)
    const std::filesystem::path home = environment_path("HOME");
    if (home.empty()) {
        return {};
    }
    return home / "Library" / "Application Support" / "UltraSimple" / "config.json";
#else
    std::filesystem::path base = environment_path("XDG_CONFIG_HOME");
    if (base.empty()) {
        const std::filesystem::path home = environment_path("HOME");
        if (home.empty()) {
            return {};
        }
        base = home / ".config";
    }
    return base / "ultrasimple" / "config.json";
#endif
}

Config load_config(const std::filesystem::path& path, bool must_exist) {
    std::error_code ignored;
    if (!std::filesystem::exists(path, ignored)) {
        if (must_exist) {
            throw ConfigError(path.string() + ": file not found");
        }
        return Config{};
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        throw ConfigError(path.string() + ": cannot be read");
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    try {
        return parse_config(buffer.str());
    } catch (const ConfigError& error) {
        throw ConfigError(path.string() + ": " + error.what());
    }
}

}  // namespace ultrasimple::cmd
