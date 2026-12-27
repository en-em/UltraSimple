#pragma once

#include <filesystem>
#include <functional>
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

    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = default;
    Session& operator=(Session&&) = default;

    Outcome execute(const Command& command);

    // Parses and executes one line. A blank line or comment succeeds silently.
    Outcome execute_line(std::string_view line);

    // True if any open model differs from what was last loaded or saved. A
    // command can change a model other than the current one (set inside a
    // submodel).
    [[nodiscard]] bool dirty() const;

    // The names of the files of the open models that have unsaved changes, in
    // the order they were opened. A model without a file is not listed.
    [[nodiscard]] std::vector<std::string> unsaved_files() const;

    [[nodiscard]] bool can_undo() const noexcept { return workspace_->can_undo(); }
    [[nodiscard]] bool can_redo() const noexcept { return workspace_->can_redo(); }

    [[nodiscard]] const core::Document& document() const noexcept { return *document_; }
    [[nodiscard]] const std::vector<std::string>& load_warnings() const noexcept {
        return load_warnings_;
    }
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return file_; }

    // The folder that relative submodel paths start from: the folder of the
    // model's file, made absolute once when the session is created. Empty when
    // the session has no file.
    [[nodiscard]] const std::filesystem::path& base_directory() const noexcept {
        return base_directory_;
    }

    // Loads the files of the model's submodels, for evaluating expressions that
    // read from them. Null when the session has no file.
    [[nodiscard]] core::ChildSource* child_source() const noexcept { return children_.get(); }

    // The submodels whose files cannot be used right now, with the reason. The
    // files are read each time, so the answer follows changes on disk, and a
    // model that is open follows its unsaved edits. Empty when the session has
    // no file.
    [[nodiscard]] std::vector<UnresolvedSubmodel> unresolved_submodels() const;

private:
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

    // Runs `apply` as one undoable change. `apply` returns the message to show
    // and throws std::exception to refuse.
    Outcome edit(const std::function<std::string()>& apply);

    // Throws if the edit just made added an expression that refers to an
    // unresolved submodel. `before` is the model before the edit.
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

    // The order matters: each member is set from the ones above it.
    std::shared_ptr<Workspace> workspace_;
    ModelId model_;
    std::shared_ptr<core::Document> document_;  // the model, owned by the workspace
    std::filesystem::path file_;
    std::filesystem::path base_directory_;
    std::shared_ptr<core::ChildSource> children_;
    NamePrefixes prefixes_;
    std::vector<std::string> load_warnings_;
    core::Uuid current_;  // where new shapes and coordinate systems go
};

}  // namespace ultrasimple::cmd
