#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "core/document.hpp"
#include "core/uuid.hpp"

namespace ultrasimple::cmd {

// True if both paths name the same file. Case, symbolic links and ".." parts do
// not matter when the files exist (they are compared by file identity). A path
// that does not exist is compared by its normalised text.
[[nodiscard]] bool same_file(const std::filesystem::path& a, const std::filesystem::path& b);

// Why the file behind a submodel cannot be used, or an empty string if it can.
// `container` is the absolute path of the file that holds the submodel (it does
// not have to exist yet); `stored_path` is the path as stored, relative to the
// container's folder. A file cannot be used if it is missing or unreadable, is
// not a valid model, does not evaluate on its own, or would include the
// container (or itself) directly or through other submodels. A chain nested
// more than 32 levels deep is refused with a message that says so. A file
// further down the chain that cannot be read ends that branch: it is not a
// problem of this submodel.
[[nodiscard]] std::string submodel_problem(const std::filesystem::path& container,
                                           const std::string& stored_path);

struct UnresolvedSubmodel {
    core::Uuid id;
    std::string name;
    std::string path;
    std::string reason;
};

// The submodels of `document` whose files cannot be used (see submodel_problem).
[[nodiscard]] std::vector<UnresolvedSubmodel> find_unresolved(
    const core::Document& document, const std::filesystem::path& container);

}  // namespace ultrasimple::cmd
