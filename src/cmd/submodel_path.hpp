#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ultrasimple::cmd {

// The path given for a submodel is not usable.
class SubmodelPathError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// The form in which a submodel path is stored in the model file: the text as
// typed, with '\' turned into '/'. Throws SubmodelPathError for an empty path,
// an absolute path (leading '/' or '\', or a drive letter such as "C:"). A path
// with ".." parts is allowed.
[[nodiscard]] std::string normalize_submodel_path(std::string_view text);

// Where a stored path points: relative paths are taken from `base_directory`,
// the folder of the file that holds the container model, never from the
// current working directory.
[[nodiscard]] std::filesystem::path resolve_submodel_path(
    const std::filesystem::path& base_directory, const std::string& stored);

}  // namespace ultrasimple::cmd
