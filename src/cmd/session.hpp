#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cmd/command.hpp"
#include "cmd/name_generator.hpp"
#include "cmd/submodel_check.hpp"
#include "cmd/workspace.hpp"
#include "core/child_source.hpp"
#include "core/document.hpp"
#include "core/uuid.hpp"
#include "io/file_data.hpp"

namespace ultrasimple::cmd {

// The model file could not be opened.
class SessionError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Result of executing one command.
struct Outcome {
    bool ok{true};
    std::string message;              // what to show the user (may be empty)
    bool quit{false};                 // the user asked to leave
    bool confirmation_needed{false};  // not done: repeat with 'force' to proceed
    // Set by 'open': the text to give to Session::new_window() to get the window
    // that was asked for. Empty for every other command. The session does not
    // open windows itself; a front end that can, does.
    std::string open_window;

    [[nodiscard]] static Outcome success(std::string message = {}) {
        Outcome outcome;
        outcome.message = std::move(message);
        return outcome;
    }
    [[nodiscard]] static Outcome failure(std::string message) {
        Outcome outcome;
        outcome.ok = false;
        outcome.message = std::move(message);
        return outcome;
    }
};

// One window's view of an open model, plus the commands that change it. The
// model itself, its saved state and the undo history live in a Workspace that
// the session owns (and, later, shares with other sessions). Every command that
// changes the model is all-or-nothing: if it fails, or leaves a model that does
// not evaluate, the model is exactly as it was before. Successful changes can be
// undone and redone; nothing is written to disk until 'save'.
//
// A session has a viewed model, the root of what the window draws, and an active
// model, the one that commands act on (D57). They are the same until 'edit
// <path>' makes a submodel active; 'edit' alone makes the viewed model active
// again.
//
// Several sessions can share one workspace, one per window (D57, #83): new_window()
// makes a session for another model of the workspace. They then see each
// other's unsaved edits and share one undo history, and a command is refused if
// it would leave the model of any window unable to evaluate.
//
// A session cannot be copied, since a copy would share the model and the
// history with the original; it can be moved.
class Session {
public:
    // Opens an existing file. Throws SessionError if it cannot be read or is
    // not a valid model. Problems that did not stop loading are in
    // load_warnings(); that includes submodels whose files cannot be used.
    [[nodiscard]] static Session open(const std::filesystem::path& file,
                                      NamePrefixes prefixes = {});

    // Wraps a document. `file` is where 'save' writes; it may be empty.
    Session(core::Document document, std::filesystem::path file, NamePrefixes prefixes = {},
            std::vector<std::string> load_warnings = {});

    // A session that views `model`, a model that is already open in `workspace`,
    // and shares the workspace with the other sessions on it. Throws
    // std::out_of_range if there is no such model.
    [[nodiscard]] static Session attach(std::shared_ptr<Workspace> workspace, ModelId model,
                                        NamePrefixes prefixes = {});

    // A session on the same workspace for the model that `what` names. A name is
    // looked up first: a chain of submodel names such as mid.baz, resolved from
    // this session's viewed model, as for 'edit'. Only if `what` does not begin
    // with the name of a submodel, or that chain leads nowhere and a model file
    // exists at `what`, is it taken as a path: relative to the folder of the
    // viewed model's file, or absolute. Throws EditError if neither works; nothing
    // changes then.
    [[nodiscard]] Session new_window(const std::string& what);

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = default;
    Session& operator=(Session&&) = default;

    Outcome execute(const Command& command);

    // Parses and executes one line. A blank line or comment succeeds silently.
    Outcome execute_line(std::string_view line);

    // A new gesture id, for a series of commands that one user action makes, such
    // as a slider drag (#84). The same id is never given twice in a workspace,
    // also across its windows.
    [[nodiscard]] std::uint64_t begin_gesture() noexcept { return workspace_->begin_gesture(); }

    // The same as the two calls above, run under `gesture`: the steps that they
    // record in the undo history are merged into one for as long as nothing else
    // is recorded in between, so that one 'undo' goes back to before the first.
    // A command that fails is not recorded and does not end the gesture.
    Outcome execute(const Command& command, std::uint64_t gesture);
    Outcome execute_line(std::string_view line, std::uint64_t gesture);

    // True if any open model differs from what was last loaded or saved. A
    // command can change a model other than the current one (set inside a
    // submodel).
    [[nodiscard]] bool dirty() const;

    // The names of the files of the open models that have unsaved changes, in
    // the order they were opened. A model without a file is not listed.
    [[nodiscard]] std::vector<std::string> unsaved_files() const;

    [[nodiscard]] bool can_undo() const noexcept { return workspace_->can_undo(); }
    [[nodiscard]] bool can_redo() const noexcept { return workspace_->can_redo(); }

    // The workspace this session works on, shared with the other windows.
    [[nodiscard]] const std::shared_ptr<Workspace>& workspace() const noexcept {
        return workspace_;
    }
    // The model this session views, as an id in its workspace.
    [[nodiscard]] ModelId viewed_model() const noexcept { return viewed_model_; }

    // The viewed model: the root of the scene.
    [[nodiscard]] const core::Document& document() const noexcept {
        return workspace_->document(viewed_model_);
    }
    // The model that commands act on; the viewed model unless 'edit' changed it.
    [[nodiscard]] const core::Document& active_document() const noexcept { return *document_; }
    [[nodiscard]] bool is_viewing_active() const noexcept;

    [[nodiscard]] const std::vector<std::string>& load_warnings() const noexcept {
        return load_warnings_;
    }
    // The file of the viewed model, as it was given when the session was created.
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return viewed_file_; }
    // The file of the active model.
    [[nodiscard]] const std::filesystem::path& active_file() const noexcept { return file_; }

    // The folder that relative submodel paths start from: the folder of the
    // active model's file, made absolute once when the model was made active.
    // Empty when that model has no file.
    [[nodiscard]] const std::filesystem::path& base_directory() const noexcept {
        return base_directory_;
    }

    // Loads the files of the active model's submodels, for evaluating
    // expressions that read from them. Null when the model has no file.
    [[nodiscard]] core::ChildSource* child_source() const noexcept { return children_.get(); }

    // The same for the viewed model. This is the one to build the scene with:
    // a source is tied to the model it serves, so the active model's source
    // would treat an instance of the active model itself as an include loop.
    [[nodiscard]] core::ChildSource* viewed_child_source() const noexcept {
        return viewed_children_.get();
    }

    // The submodels of the active model whose files cannot be used right now,
    // with the reason. The files are read each time, so the answer follows
    // changes on disk, and a model that is open follows its unsaved edits. Empty
    // when the model has no file.
    [[nodiscard]] std::vector<UnresolvedSubmodel> unresolved_submodels() const;

private:
    // The session of attach(): views `model` of `workspace`.
    Session(std::shared_ptr<Workspace> workspace, ModelId model, NamePrefixes prefixes);

    Outcome run(const ParamCommand& command);
    Outcome run(const BoxCommand& command);
    Outcome run(const CoordinateSystemCommand& command);
    Outcome run(const SubCommand& command);
    Outcome run(const SetCommand& command);
    Outcome run(const OverrideCommand& command);
    Outcome run(const UnsetCommand& command);
    Outcome run(const HideCommand& command);
    Outcome run(const ShowCommand& command);
    Outcome run(const AttrCommand& command);
    Outcome run(const UnattrCommand& command);
    Outcome run(const RenameCommand& command);
    Outcome run(const DeleteCommand& command);
    Outcome run(const MoveCommand& command);
    Outcome run(const UseCommand& command);
    Outcome run(const ListCommand& command);
    Outcome run(const UndoCommand& command);
    Outcome run(const RedoCommand& command);
    Outcome run(const SaveCommand& command);
    Outcome run(const QuitCommand& command);
    Outcome run(const HelpCommand& command);
    Outcome run(const EditCommand& command);
    Outcome run(const OpenCommand& command);
    Outcome run(const PinCommand& command);
    Outcome run(const UnpinCommand& command);

    // Makes `target` the active model: the members below that describe "the
    // model" are pointed at it, and the working coordinate system of the model
    // that was active is kept for when it becomes active again.
    void make_active(ModelId target);

    // The model that `path` leads to from the viewed model, opened in the
    // workspace. Throws EditError if the path does not lead to a usable submodel.
    ModelId resolve_model_path(const std::string& path);

    // The model that new_window() opens for `what`: a submodel chain first, a
    // file only if no submodel is meant. Throws EditError.
    ModelId resolve_window_target(const std::string& what);

    // Throws EditError if a model that some window views, other than the active
    // one, no longer evaluates. A command that changed the active model calls it
    // (through edit() and `set` inside a submodel). The active model is checked
    // by the command itself.
    void check_viewed_evaluates() const;

    // Runs `apply` as one undoable change. `apply` returns the message to show
    // and throws std::exception to refuse.
    Outcome edit(const std::function<std::string()>& apply);

    // Throws if the edit just made added an expression that refers to an
    // unresolved submodel, or broke a model that a window views. `before` is the
    // model before the edit.
    void reject_new_references_to_unresolved(const io::FileData& before) const;

    // Sets the model back to `data`, for a command that was refused.
    void restore(const io::FileData& data);

    // Moves the current coordinate system to the root if it no longer exists.
    void fix_current();

    [[nodiscard]] core::Uuid root_coordinate_system() const;
    [[nodiscard]] core::Uuid require_current() const;
    [[nodiscard]] core::Uuid find_coordinate_system(const std::string& name) const;
    [[nodiscard]] std::string new_name(const std::optional<std::string>& given,
                                       NameKind kind) const;

    // The order matters: each member is set from the ones above it. model_,
    // document_, file_, base_directory_, children_ and current_ describe the
    // ACTIVE model; the viewed_ members keep the model the session was created
    // with.
    std::shared_ptr<Workspace> workspace_;
    ModelId model_;
    std::shared_ptr<core::Document> document_;  // the model, owned by the workspace
    std::filesystem::path file_;
    std::filesystem::path base_directory_;
    std::shared_ptr<core::ChildSource> children_;
    ModelId viewed_model_ = model_;
    std::filesystem::path viewed_file_ = file_;
    std::filesystem::path viewed_base_directory_ = base_directory_;
    std::shared_ptr<core::ChildSource> viewed_children_ = children_;
    NamePrefixes prefixes_;
    std::vector<std::string> load_warnings_;
    core::Uuid current_;  // where new shapes and coordinate systems go
    std::map<ModelId, core::Uuid> current_by_model_;  // the same, for the other models
    ViewerLease viewer_;  // tells the workspace which model this window views
};

}  // namespace ultrasimple::cmd
