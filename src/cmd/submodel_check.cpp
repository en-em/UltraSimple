#include "cmd/submodel_check.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "cmd/file_child_source.hpp"
#include "cmd/submodel_path.hpp"
#include "cmd/workspace.hpp"
#include "core/dimension_fields.hpp"
#include "core/evaluator.hpp"
#include "core/pure_expression.hpp"
#include "core/reference.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// The deepest chain of submodels that is followed when looking for a loop.
constexpr std::size_t kMaxDepth = 32;

// A child file that cannot be used; the message is the reason.
class ChildProblem : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

std::filesystem::path canonical_or_normal(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::path result = std::filesystem::weakly_canonical(path, error);
    if (error) {
        return path.lexically_normal();
    }
    return result;
}

std::string joined(const std::vector<std::string>& items, const std::string& separator) {
    std::string result;
    for (const std::string& item : items) {
        if (!result.empty()) {
            result += separator;
        }
        result += item;
    }
    return result;
}

// Reads a model as plain data: from memory if it is open in `workspace`,
// otherwise from the file. Throws ChildProblem with the reason.
io::FileData read_model(const std::filesystem::path& file, Workspace* workspace) {
    if (workspace != nullptr) {
        if (const std::optional<ModelId> open = workspace->find(file)) {
            return io::snapshot(workspace->document(*open));
        }
    }
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        throw ChildProblem("file not found");
    }
    std::string text;
    try {
        text = io::read_text_file(file);
    } catch (const std::exception&) {
        throw ChildProblem("file not readable");
    }
    try {
        return io::parse_json_text(text);
    } catch (const std::exception& problem) {
        throw ChildProblem(std::string("not a valid model file: ") + problem.what());
    }
}

bool on_stack(const std::vector<std::filesystem::path>& stack,
              const std::filesystem::path& file) {
    return std::any_of(stack.begin(), stack.end(), [&file](const std::filesystem::path& entry) {
        return same_file(entry, file);
    });
}

// Follows the submodels listed in `data` (a model stored in `folder`) and
// throws if one of them leads back to a file already on `stack`. `chain` holds
// the file names along the way, for the message.
void check_no_loop(const io::FileData& data, const std::filesystem::path& folder,
                   std::vector<std::filesystem::path>& stack, std::vector<std::string>& chain,
                   Workspace* workspace) {
    if (stack.size() > kMaxDepth) {
        throw ChildProblem("submodels are nested more than " + std::to_string(kMaxDepth) +
                           " levels deep");
    }
    for (const io::SubmodelData& entry : data.submodels) {
        const std::filesystem::path child =
            canonical_or_normal(resolve_submodel_path(folder, entry.path));
        chain.push_back(child.filename().string());
        if (on_stack(stack, child)) {
            throw ChildProblem("it would include itself: " + joined(chain, " -> "));
        }
        std::optional<io::FileData> next;
        try {
            next = read_model(child, workspace);
        } catch (const ChildProblem&) {
            next.reset();
        }
        if (next.has_value()) {
            stack.push_back(child);
            check_no_loop(*next, child.parent_path(), stack, chain, workspace);
            stack.pop_back();
        }
        chain.pop_back();
    }
}

bool is_id(const std::string& text, const core::Uuid& id) {
    core::Uuid parsed;
    return core::Uuid::parse(text, parsed) && parsed == id;
}

// The outcome of checking one target. `readable` is false when a file on the
// way cannot be read; `reason` is empty when the target still fits.
struct Verdict {
    bool readable = true;
    std::string reason;
};

// Follows `target` from the child whose data is `data` (stored in `file`) and
// says whether it still fits. For an override the target ends in a parameter id
// or in a shape id and a field name; for a hide it ends in a shape id. All
// segments before that are instances to pass through, each in the file of the
// one before.
Verdict check_target(io::FileData data, std::filesystem::path file,
                     const core::Reference& target, bool is_hide, Workspace* workspace) {
    const auto& segments = target.segments();
    const bool field = !is_hide && !target.last().is_identity();
    const std::size_t instance_count = field ? segments.size() - 2 : segments.size() - 1;

    for (std::size_t i = 0; i < instance_count; ++i) {
        const auto found = std::find_if(
            data.submodels.begin(), data.submodels.end(),
            [&](const io::SubmodelData& entry) { return is_id(entry.id, segments[i].id); });
        if (found == data.submodels.end()) {
            return {true, "submodel deleted in " + file.filename().string()};
        }
        const std::filesystem::path next =
            canonical_or_normal(resolve_submodel_path(file.parent_path(), found->path));
        try {
            data = read_model(next, workspace);
        } catch (const ChildProblem&) {
            return {false, {}};
        }
        file = next;
    }

    const std::string where = file.filename().string();
    const core::Uuid& id = segments[instance_count].id;

    if (is_hide) {
        const bool exists = std::any_of(
            data.shapes.begin(), data.shapes.end(),
            [&](const io::ShapeData& entry) { return is_id(entry.id, id); });
        if (!exists) {
            return {true, "shape deleted in " + where};
        }
        return {};
    }

    if (!field) {
        const auto found = std::find_if(
            data.parameters.begin(), data.parameters.end(),
            [&](const io::ParameterData& entry) { return is_id(entry.id, id); });
        if (found == data.parameters.end()) {
            return {true, "parameter deleted in " + where};
        }
        if (!core::is_pure_expression(found->expr)) {
            return {true, "parameter is no longer a plain number in " + where};
        }
        return {};
    }

    const auto found = std::find_if(
        data.shapes.begin(), data.shapes.end(),
        [&](const io::ShapeData& entry) { return is_id(entry.id, id); });
    if (found == data.shapes.end()) {
        return {true, "shape deleted in " + where};
    }
    const std::string& name = target.last().name;
    const std::optional<core::PrimitiveType> type = io::primitive_from_name(found->type);
    std::optional<std::size_t> index;
    if (type.has_value()) {
        index = core::dimension_field_index(*type, name);
    }
    if (!index.has_value() || *index >= found->dimensions.size()) {
        return {true, "shape has no field '" + name + "' in " + where};
    }
    if (!core::is_pure_expression(found->dimensions[*index])) {
        return {true, "field '" + name + "' is no longer a plain number in " + where};
    }
    return {};
}

}  // namespace

bool same_file(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::error_code error;
    if (std::filesystem::equivalent(a, b, error) && !error) {
        return true;
    }
    return canonical_or_normal(a) == canonical_or_normal(b);
}

std::string submodel_problem(const std::filesystem::path& container,
                             const std::string& stored_path, Workspace* workspace) {
    try {
        const std::filesystem::path self = canonical_or_normal(container);
        const std::filesystem::path file =
            canonical_or_normal(resolve_submodel_path(container.parent_path(), stored_path));
        if (same_file(file, self)) {
            throw ChildProblem("a model cannot include itself");
        }

        const io::FileData data = read_model(file, workspace);

        // The loop check comes first: evaluating the child may load its own
        // submodels, which would not end if the files include each other.
        std::vector<std::filesystem::path> stack{self, file};
        std::vector<std::string> chain{self.filename().string(), file.filename().string()};
        check_no_loop(data, file.parent_path(), stack, chain, workspace);

        try {
            io::LoadResult child = io::build_document(data);
            std::shared_ptr<core::ChildSource> children;
            if (workspace != nullptr) {
                children = workspace->child_source_for(file);
            } else {
                children = std::make_shared<FileChildSource>(file);
            }
            core::ModelEvaluator evaluator(child.document, children.get());
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw ChildProblem("does not evaluate: " + report.problems.front().message);
            }
        } catch (const ChildProblem&) {
            throw;
        } catch (const std::exception& problem) {
            throw ChildProblem(std::string("not a valid model file: ") + problem.what());
        }
        return {};
    } catch (const ChildProblem& problem) {
        return problem.what();
    }
}

std::vector<UnresolvedSubmodel> find_unresolved(const core::Document& document,
                                                const std::filesystem::path& container,
                                                Workspace* workspace) {
    std::vector<UnresolvedSubmodel> result;
    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* instance = document.submodel(id);
        std::string reason = submodel_problem(container, instance->path(), workspace);
        if (!reason.empty()) {
            result.push_back({id, instance->name(), instance->path(), std::move(reason)});
        }
    }
    return result;
}

std::vector<StaleEntry> find_stale(const core::Document& document,
                                   const std::filesystem::path& container,
                                   Workspace* workspace) {
    std::vector<StaleEntry> result;
    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* instance = document.submodel(id);
        if (instance->overrides().empty() && instance->hides().empty()) {
            continue;
        }
        try {
            const std::filesystem::path file = canonical_or_normal(
                resolve_submodel_path(container.parent_path(), instance->path()));
            const io::FileData data = read_model(file, workspace);
            for (const core::SubmodelOverride& change : instance->overrides()) {
                const Verdict verdict = check_target(data, file, change.target, false, workspace);
                if (verdict.readable && !verdict.reason.empty()) {
                    result.push_back({id, instance->name(), false, change.name, verdict.reason});
                }
            }
            for (const core::SubmodelHide& hide : instance->hides()) {
                const Verdict verdict = check_target(data, file, hide.target, true, workspace);
                if (verdict.readable && !verdict.reason.empty()) {
                    result.push_back({id, instance->name(), true, hide.name, verdict.reason});
                }
            }
        } catch (const std::exception&) {
            continue;
        }
    }
    return result;
}

}  // namespace ultrasimple::cmd
