#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "cmd/edit_support.hpp"
#include "cmd/session.hpp"
#include "cmd/submodel_check.hpp"
#include "cmd/submodel_path.hpp"
#include "core/evaluator.hpp"
#include "io/snapshot.hpp"

// The viewed and the active model (D57). The viewed model is the root of the
// scene; the active model is the one that commands act on. Every command that
// works on "the model" uses document_, file_, base_directory_, children_ and
// current_, so making another model active means pointing those at it.
namespace ultrasimple::cmd {
namespace {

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

// The name to show for a model: its file name, or "the model" if it has none.
std::string label_of(const std::filesystem::path& file) {
    return file.empty() ? std::string("the model") : file.filename().string();
}

// The folder of `file`, as an absolute path; empty if there is no file.
std::filesystem::path folder_of(const std::filesystem::path& file) {
    if (file.empty()) {
        return {};
    }
    std::error_code error;
    const std::filesystem::path made_absolute = std::filesystem::absolute(file, error);
    if (error) {
        return file.parent_path();
    }
    error.clear();
    const std::filesystem::path full = std::filesystem::weakly_canonical(made_absolute, error);
    return (error ? made_absolute : full).parent_path();
}

}  // namespace

Session::Session(std::shared_ptr<Workspace> workspace, ModelId model, NamePrefixes prefixes)
    : workspace_(std::move(workspace)),
      model_(model),
      document_(workspace_->shared_document(model)),
      file_(workspace_->file(model)),
      base_directory_(folder_of(file_)),
      children_(workspace_->child_source(model)),
      prefixes_(std::move(prefixes)),
      load_warnings_(workspace_->load_warnings(model)) {
    current_ = root_coordinate_system();
    viewer_ = ViewerLease(workspace_, viewed_model_);
}

Session Session::attach(std::shared_ptr<Workspace> workspace, ModelId model,
                        NamePrefixes prefixes) {
    if (workspace == nullptr) {
        throw std::invalid_argument("a session needs a workspace");
    }
    return Session(std::move(workspace), model, std::move(prefixes));
}

Session Session::new_window(const std::string& what) {
    const ModelId target = resolve_window_target(what);
    return attach(workspace_, target, prefixes_);
}

bool Session::is_viewing_active() const noexcept { return model_ == viewed_model_; }

void Session::make_active(ModelId target) {
    if (target == model_) {
        return;
    }
    current_by_model_[model_] = current_;
    model_ = target;
    document_ = workspace_->shared_document(target);
    if (target == viewed_model_) {
        file_ = viewed_file_;
        base_directory_ = viewed_base_directory_;
    } else {
        file_ = workspace_->file(target);
        base_directory_ = file_.parent_path();
    }
    children_ = workspace_->child_source(target);
    const auto found = current_by_model_.find(target);
    current_ = found != current_by_model_.end() ? found->second : core::Uuid();
    fix_current();
}

// A command checks the model it acts on. Every other model that a window views
// reads from it (through its submodels and overrides), so an edit that the
// active model accepts can still break what another window, or this one, shows.
// Each is evaluated as a copy, as the scene does, so the cached values of its
// document are left as they were.
void Session::check_viewed_evaluates() const {
    for (const ModelId viewed : workspace_->viewed_models()) {
        if (viewed == model_) {
            continue;
        }
        const bool own = viewed == viewed_model_;
        const std::string label = label_of(workspace_->file(viewed));
        const std::string where = own ? " (the viewed model)" : " (viewed in another window)";
        try {
            io::LoadResult copy = io::build_document(io::snapshot(workspace_->document(viewed)));
            const std::shared_ptr<core::ChildSource> children =
                own ? viewed_children_ : workspace_->child_source(viewed);
            core::ModelEvaluator evaluator(copy.document, children.get());
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw EditError("the model would no longer evaluate in " + label + where + ": " +
                                report.problems.front().message);
            }
        } catch (const EditError&) {
            throw;
        } catch (const std::exception& error) {
            throw EditError(label + where + ": " + error.what());
        }
    }
}

// Follows `path` (submodel names separated by dots) from the viewed model and
// opens each model on the way in the workspace. Throws EditError, changing
// nothing that the user can see, if a name on the way is not a submodel or its
// file cannot be used.
ModelId Session::resolve_model_path(const std::string& path) {
    if (viewed_base_directory_.empty()) {
        throw EditError("this model has no file, so a submodel cannot be reached");
    }
    ModelId at = viewed_model_;
    std::filesystem::path container = viewed_base_directory_ / viewed_file_.filename();
    for (const std::string& name : split_dots(path)) {
        const core::Document& document = workspace_->document(at);
        core::Uuid id;
        try {
            id = document.resolve_or_throw(name);
        } catch (const std::exception& error) {
            throw EditError(std::string(error.what()) + " (in " + label_of(container) + ")");
        }
        const core::Submodel* instance = document.submodel(id);
        if (instance == nullptr) {
            throw EditError("'" + name + "' is a " + kind_label(document, id) + " of " +
                            label_of(container) + ", not a submodel");
        }
        const std::string problem =
            submodel_problem(container, instance->path(), workspace_.get());
        if (!problem.empty()) {
            throw EditError("submodel '" + name + "' is unresolved (" + problem +
                            "), so it cannot be edited");
        }
        at = workspace_->open(resolve_submodel_path(container.parent_path(), instance->path()));
        container = workspace_->file(at);
    }
    return at;
}

// Submodel names win over paths: `mid.baz` is the chain mid, baz when mid is a
// submodel of the viewed model, even if a file of that name exists. The text is
// taken as a path when it does not begin with a submodel name, or when the chain
// fails and a model file is there.
ModelId Session::resolve_window_target(const std::string& what) {
    std::string chain_error;
    bool begins_with_submodel = false;
    if (!what.empty() && !viewed_base_directory_.empty()) {
        const core::Document& viewed = workspace_->document(viewed_model_);
        try {
            const std::string first = what.substr(0, what.find('.'));
            begins_with_submodel = viewed.submodel(viewed.resolve_or_throw(first)) != nullptr;
        } catch (const std::exception&) {
            begins_with_submodel = false;
        }
    }
    if (begins_with_submodel) {
        try {
            return resolve_model_path(what);
        } catch (const EditError& error) {
            chain_error = error.what();
        }
    }

    if (!what.empty()) {
        std::filesystem::path file{what};
        if (file.is_relative() && !viewed_base_directory_.empty()) {
            file = viewed_base_directory_ / file;
        }
        std::error_code error;
        if (std::filesystem::is_regular_file(file, error)) {
            try {
                return workspace_->open(file);
            } catch (const std::exception& problem) {
                throw EditError(what + ": " + problem.what());
            }
        }
    }
    if (!chain_error.empty()) {
        throw EditError(chain_error);
    }
    throw EditError("'" + what + "' is neither a submodel of " + label_of(viewed_file_) +
                    " nor a model file");
}

Outcome Session::run(const EditCommand& command) {
    try {
        const ModelId target =
            command.path.has_value() ? resolve_model_path(*command.path) : viewed_model_;
        make_active(target);
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }
    const std::string active = label_of(file_);
    if (is_viewing_active()) {
        return Outcome::success("Now editing " + active);
    }
    return Outcome::success("Now editing " + active + " (viewing " + label_of(viewed_file_) + ")");
}

}  // namespace ultrasimple::cmd
