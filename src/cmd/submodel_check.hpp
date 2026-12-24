#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "core/document.hpp"
#include "core/uuid.hpp"

namespace ultrasimple::cmd {

class Workspace;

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
//
// With a `workspace`, a model that is open in it is taken as it is in memory,
// unsaved edits included, and read from disk only if it is not open (D56).
[[nodiscard]] std::string submodel_problem(const std::filesystem::path& container,
                                           const std::string& stored_path,
                                           Workspace* workspace = nullptr);

struct UnresolvedSubmodel {
    core::Uuid id;
    std::string name;
    std::string path;
    std::string reason;
};

// The submodels of `document` whose files cannot be used (see submodel_problem).
[[nodiscard]] std::vector<UnresolvedSubmodel> find_unresolved(
    const core::Document& document, const std::filesystem::path& container,
    Workspace* workspace = nullptr);

// An override or a hide that no longer fits the files below it (D53): the
// parameter or shape it names was deleted, a submodel on its way was deleted,
// a parameter or dimension is no longer a plain number, or the field is gone.
// It is kept in the container and reported, but not applied.
struct StaleEntry {
    core::Uuid submodel;       // the instance of the container that holds the entry
    std::string submodel_name;
    bool is_hide{false};
    std::string label;         // the name shown to the user, such as "inner.k"
    std::string reason;        // for example "parameter deleted in inner.usm"
};

// Checks the overrides and hides of every submodel of `document` against the
// files they point into, following the chain of child files for a target that
// goes through several instances. `container` is the absolute path of the file
// that holds `document`. A submodel, or a file further down the chain, that
// cannot be read is skipped: that is an unresolved submodel, not a stale entry.
// Models open in `workspace` are taken from memory, as for submodel_problem.
[[nodiscard]] std::vector<StaleEntry> find_stale(const core::Document& document,
                                                 const std::filesystem::path& container,
                                                 Workspace* workspace = nullptr);

}  // namespace ultrasimple::cmd
