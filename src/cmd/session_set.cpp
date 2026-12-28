#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cmd/edit_support.hpp"
#include "cmd/session.hpp"
#include "cmd/submodel_check.hpp"
#include "cmd/submodel_path.hpp"
#include "core/evaluator.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// The deepest chain of submodels that is followed when counting instances.
constexpr std::size_t kMaxDepth = 32;

std::vector<std::string> split_dots(const std::string& text) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (;;) {
        const std::size_t dot = text.find('.', start);
        if (dot == std::string::npos) {
            parts.push_back(text.substr(start));
            return parts;
        }
        parts.push_back(text.substr(start, dot - start));
        start = dot + 1;
    }
}

std::string join_from(const std::vector<std::string>& parts, std::size_t begin) {
    std::string result;
    for (std::size_t i = begin; i < parts.size(); ++i) {
        if (i > begin) {
            result += '.';
        }
        result += parts[i];
    }
    return result;
}

// The submodel `name` in `document`, or null if there is no such name or it is
// something else.
const core::Submodel* submodel_named(const core::Document& document, const std::string& name) {
    try {
        return document.submodel(document.resolve_or_throw(name));
    } catch (const std::exception&) {
        return nullptr;
    }
}

// When a value of `set` is not valid in the model that is edited but is valid in
// the current one, 'set!' is what the user probably wants: it overrides the
// target with a value that is read in the current model (D56).
std::string override_hint(const SetCommand& command, const core::Document& here,
                          core::ChildSource* here_children, const core::Document& there,
                          core::ChildSource* there_children) {
    const std::string* text = std::get_if<std::string>(&command.value);
    if (text == nullptr) {
        return {};
    }
    try {
        (void)stored(there, there_children, *text);
        return {};
    } catch (const std::exception&) {
    }
    try {
        (void)stored(here, here_children, *text);
    } catch (const std::exception&) {
        return {};
    }
    return "; the value is valid in this model, so 'set! " + command.target + " = " + *text +
           "' would override the target here with it";
}

// How many instances of the file `target` the model `document` has once every
// submodel is expanded. `container` is the file of `document`.
std::size_t count_instances(const core::Document& document, core::ChildSource* children,
                            const std::filesystem::path& container,
                            const std::filesystem::path& target, std::size_t depth) {
    if (children == nullptr || depth > kMaxDepth) {
        return 0;
    }
    std::size_t count = 0;
    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* instance = document.submodel(id);
        const std::filesystem::path file =
            resolve_submodel_path(container.parent_path(), instance->path());
        if (same_file(file, target)) {
            ++count;
        }
        const core::LoadedChild loaded = children->load(*instance);
        if (loaded.ok() && loaded.document != nullptr) {
            count += count_instances(*loaded.document, loaded.source.get(), file, target,
                                     depth + 1);
        }
    }
    return count;
}

// The overrides and hides, in every open model, that no longer fit the files
// below them (D53).
struct StaleCount {
    std::size_t overrides{0};
    std::size_t hides{0};
};

StaleCount count_stale(Workspace& workspace) {
    StaleCount total;
    for (ModelId id = 0; id < workspace.size(); ++id) {
        if (workspace.file(id).empty()) {
            continue;
        }
        try {
            for (const StaleEntry& entry :
                 find_stale(workspace.document(id), workspace.file(id), &workspace)) {
                (entry.is_hide ? total.hides : total.overrides) += 1;
            }
        } catch (const std::exception&) {
            continue;
        }
    }
    return total;
}

// "; 2 overrides became stale (kept, not applied)", or nothing if the edit made
// none stale.
std::string became_stale(const StaleCount& before, const StaleCount& after) {
    const std::size_t overrides =
        after.overrides > before.overrides ? after.overrides - before.overrides : 0;
    const std::size_t hides = after.hides > before.hides ? after.hides - before.hides : 0;
    std::vector<std::string> parts;
    if (overrides > 0) {
        parts.push_back(std::to_string(overrides) + (overrides == 1 ? " override" : " overrides"));
    }
    if (hides > 0) {
        parts.push_back(std::to_string(hides) + (hides == 1 ? " hide" : " hides"));
    }
    if (parts.empty()) {
        return {};
    }
    return "; " + joined(parts, " and ") + " became stale (kept, not applied)";
}

}  // namespace

std::vector<std::string> Session::unsaved_files() const {
    std::vector<std::string> names;
    for (const ModelId id : workspace_->dirty_models()) {
        if (!workspace_->file(id).empty()) {
            names.push_back(workspace_->file(id).filename().string());
        }
    }
    return names;
}

// "set a.b.c.name.field = value": the path is split at the last submodel it
// passes through, and the command is carried out in the model that submodel
// stands for, as if that model were the current one (D56). Any other target is
// a name or name.field of the current model.
Outcome Session::run(const SetCommand& command) {
    const std::vector<std::string> segments = split_dots(command.target);
    if (segments.size() < 2 || submodel_named(*document_, segments.front()) == nullptr) {
        return edit([&]() -> std::string {
            return apply_set(*document_, children_.get(), command.target, command.value);
        });
    }

    ModelId target_id = model_;
    io::FileData before;
    bool applied = false;
    try {
        if (base_directory_.empty()) {
            throw EditError("this model has no file, so a name inside a submodel cannot be reached");
        }
        const std::filesystem::path current_file = base_directory_ / file_.filename();

        // Walk down through the submodels. The last segment or two are always the
        // name (and field) in the model reached, so the walk stops one short.
        std::filesystem::path container_file = current_file;
        std::size_t next = 0;
        while (next + 1 < segments.size()) {
            const core::Submodel* instance =
                submodel_named(workspace_->document(target_id), segments[next]);
            if (instance == nullptr) {
                break;
            }
            const std::string problem =
                submodel_problem(container_file, instance->path(), workspace_.get());
            if (!problem.empty()) {
                throw EditError("submodel '" + segments[next] + "' is unresolved (" + problem +
                                "), so nothing inside it can be set");
            }
            const std::filesystem::path file =
                resolve_submodel_path(container_file.parent_path(), instance->path());
            target_id = workspace_->open(file);
            container_file = workspace_->file(target_id);
            ++next;
        }

        const std::string label = container_file.filename().string();
        if (segments.size() - next > 2) {
            throw EditError("'" + segments[next] + "' is not a submodel of " + label +
                            " (inside a model a target is a name or name.field)");
        }

        core::Document& target = workspace_->document(target_id);
        const std::shared_ptr<core::ChildSource> target_children =
            workspace_->child_source(target_id);

        const StaleCount stale_before = count_stale(*workspace_);
        before = io::snapshot(target);
        applied = true;
        try {
            apply_set(target, target_children.get(), join_from(segments, next), command.value);
        } catch (const std::exception& error) {
            throw EditError(label + ": " + error.what() +
                            override_hint(command, *document_, children_.get(), target,
                                          target_children.get()));
        }

        // All or nothing: the model that was edited must evaluate on its own, and
        // this model must still evaluate with every instance expanded.
        {
            core::ModelEvaluator evaluator(target, target_children.get());
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw EditError(label + ": the model would no longer evaluate: " +
                                report.problems.front().message);
            }
        }
        {
            core::ModelEvaluator evaluator(*document_, children_.get());
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw EditError("the model would no longer evaluate: " +
                                report.problems.front().message);
            }
        }
        // The viewed model too, when it is not the one just checked (D57).
        check_viewed_evaluates();

        const StaleCount stale_after = count_stale(*workspace_);

        applied = false;
        Workspace::HistoryEntry step;
        step.push_back({target_id, std::move(before)});
        workspace_->record(std::move(step));
        workspace_->touch(target_id);

        std::size_t used = 0;
        try {
            used = count_instances(*document_, children_.get(), current_file, container_file, 0);
        } catch (const std::exception&) {
            used = 0;
        }
        return Outcome::success(label + " changed; used " +
                                (used == 1 ? std::string("once") : std::to_string(used) + " times") +
                                " in this model" + became_stale(stale_before, stale_after));
    } catch (const std::exception& error) {
        if (applied) {
            workspace_->replace(target_id, before);
        }
        return Outcome::failure(error.what());
    }
}

}  // namespace ultrasimple::cmd
