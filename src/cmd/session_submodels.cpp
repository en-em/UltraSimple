#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "cmd/session.hpp"
#include "cmd/submodel_check.hpp"
#include "cmd/submodel_path.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// A submodel command that cannot be carried out; the message is shown to the user.
class SubmodelError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

bool any_contains(const std::vector<std::string>& texts, const std::string& part) {
    return std::any_of(texts.begin(), texts.end(),
                       [&part](const std::string& text) { return contains(text, part); });
}

// True if some expression stored in `data` mentions `needle` ("@<uuid>").
bool mentions(const io::FileData& data, const std::string& needle) {
    for (const io::ParameterData& entry : data.parameters) {
        if (contains(entry.expr, needle)) {
            return true;
        }
    }
    for (const io::ShapeData& entry : data.shapes) {
        if (any_contains(entry.dimensions, needle) || any_contains(entry.position, needle)) {
            return true;
        }
    }
    for (const io::CoordinateSystemData& entry : data.coordinate_systems) {
        if (any_contains(entry.shift, needle) || any_contains(entry.rotate, needle)) {
            return true;
        }
    }
    return false;
}

}  // namespace

std::vector<UnresolvedSubmodel> Session::unresolved_submodels() const {
    if (base_directory_.empty() || document_->submodel_count() == 0) {
        return {};
    }
    return find_unresolved(*document_, base_directory_ / file_.filename(), workspace_.get());
}

// Called by edit() after the change was made and before it is recorded, so a
// throw here undoes the change. Besides the new references to unresolved
// submodels, this is where a command is refused if it would break the viewed
// model while another model is active (D57).
void Session::reject_new_references_to_unresolved(const io::FileData& before) const {
    check_viewed_evaluates();
    if (document_->submodel_count() == 0) {
        return;
    }
    const io::FileData after = io::snapshot(*document_);
    std::vector<core::Uuid> fresh;
    for (const core::Uuid& id : document_->submodel_ids()) {
        const std::string needle = "@" + id.str();
        if (mentions(after, needle) && !mentions(before, needle)) {
            fresh.push_back(id);
        }
    }
    if (fresh.empty()) {
        return;
    }
    for (const UnresolvedSubmodel& item : unresolved_submodels()) {
        if (std::find(fresh.begin(), fresh.end(), item.id) != fresh.end()) {
            throw SubmodelError("submodel '" + item.name + "' is unresolved (" + item.reason +
                                "), so it cannot be used in an expression");
        }
    }
}

Outcome Session::run(const SubCommand& command) {
    return edit([&]() -> std::string {
        if (base_directory_.empty()) {
            throw SubmodelError(
                "this model has no file, so a relative path has no folder to start from");
        }
        if (document_->name_is_taken(command.name)) {
            throw SubmodelError("the name '" + command.name + "' is already used");
        }
        const core::Uuid system =
            command.in.has_value() ? find_coordinate_system(*command.in) : require_current();

        const std::string stored_path =
            normalize_submodel_path(command.path.value_or(command.name + ".usm"));
        const std::string problem =
            submodel_problem(base_directory_ / file_.filename(), stored_path, workspace_.get());
        if (!problem.empty()) {
            throw SubmodelError(stored_path + ": " + problem);
        }

        document_->add_submodel(command.name, stored_path, system);
        return "Added submodel " + command.name + " (" + stored_path + ")";
    });
}

}  // namespace ultrasimple::cmd
