#include "cmd/submodel_path.hpp"

#include <algorithm>
#include <cctype>

namespace ultrasimple::cmd {

std::string normalize_submodel_path(std::string_view text) {
    std::string path(text);
    std::replace(path.begin(), path.end(), '\\', '/');

    const bool blank = std::all_of(path.begin(), path.end(), [](char c) {
        return std::isspace(static_cast<unsigned char>(c)) != 0;
    });
    if (blank) {
        throw SubmodelPathError("the path is empty");
    }
    if (path.front() == '/') {
        throw SubmodelPathError("'" + std::string(text) +
                                "' is an absolute path; use a path relative to this model's folder");
    }
    if (path.size() >= 2 && path[1] == ':' &&
        std::isalpha(static_cast<unsigned char>(path[0])) != 0) {
        throw SubmodelPathError("'" + std::string(text) +
                                "' starts with a drive letter; use a path relative to this "
                                "model's folder");
    }
    return path;
}

std::filesystem::path resolve_submodel_path(const std::filesystem::path& base_directory,
                                            const std::string& stored) {
    return (base_directory / std::filesystem::path(stored)).lexically_normal();
}

}  // namespace ultrasimple::cmd
