#pragma once

#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "cmd/command.hpp"
#include "core/child_source.hpp"
#include "core/document.hpp"
#include "core/uuid.hpp"

// What the commands that edit one model share. A command carried out in the
// model that a path leads to (#74) uses the same code as one in the current
// model, so names resolve and errors read the same way.
namespace ultrasimple::cmd {

// A command that cannot be carried out; the message is shown to the user.
class EditError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

[[nodiscard]] std::string joined(const std::vector<std::string>& items,
                                 const std::string& separator);

// Expression text as typed -> identity form for storage. Throws EditError for
// a name that is unknown or ambiguous, or a submodel that cannot be used.
[[nodiscard]] std::string stored(const core::Document& document, core::ChildSource* children,
                                 const std::string& text);
[[nodiscard]] std::vector<std::string> stored(const core::Document& document,
                                              core::ChildSource* children, const Vec3& values);

// "parameter", "shape", "submodel" or "coordinate system".
[[nodiscard]] std::string kind_label(const core::Document& document, const core::Uuid& id);

// Carries out "set target = value" in `document`, where `target` is a name or
// name.field of that document and names in the value are looked up there too.
// `children` loads the files of its submodels. Returns the message to show and
// throws std::exception to refuse; the document may then be half changed, so the
// caller restores it.
std::string apply_set(core::Document& document, core::ChildSource* children,
                      const std::string& target, const std::variant<std::string, Vec3>& value);

}  // namespace ultrasimple::cmd
