#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "core/child_source.hpp"
#include "core/document.hpp"
#include "io/file_data.hpp"

namespace ultrasimple::cmd {

// Identifies an open model inside one Workspace. Stable while the workspace
// lives: models are never closed in this version.
using ModelId = std::size_t;

// The outcome of writing one model.
struct SaveResult {
    ModelId model{0};
    std::filesystem::path file;
    std::string error;  // empty if the file was written

    [[nodiscard]] bool ok() const noexcept { return error.empty(); }
};

// The models that are open at the same time (D56): for each one its document,
// its last loaded or saved state, and a revision number that grows with every
// change. A model is found by file identity, so the same file reached by two
// paths is one entry (D51).
//
// The workspace is also the place where unsaved edits are seen: the child
// sources it hands out return an open model from memory and read from disk only
// the models that are not open. Whatever shows a model (a session, later a
// window or the scene) watches its revision to learn that it changed.
//
// It also holds the undo and redo history. One entry covers every model that a
// single command changed, so undo puts all of them back together. Several
// sessions, one per window, can share one workspace (D57): they then share the
// models, the unsaved state and this history, and the workspace knows which
// models the windows view, so that a command can check that all of them still
// evaluate.
//
// Not copyable and not movable: child sources keep a pointer to it, so it must
// outlive them.
class Workspace {
public:
    // One model as it was at some point, for the history.
    struct ModelState {
        ModelId model{0};
        io::FileData data;
    };

    // The states, before one command, of all the models it changed.
    using HistoryEntry = std::vector<ModelState>;

    Workspace() = default;
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    // Opens the model in `file`, or returns the entry that is already open for
    // that file. Throws std::exception if it cannot be read or is not a valid
    // model.
    ModelId open(const std::filesystem::path& file);

    // Adds a model that was built in memory. `file` is where save() writes; it
    // may be empty, and then the model cannot be saved.
    ModelId adopt(core::Document document, const std::filesystem::path& file);

    // The entry for `file`, if one is open.
    [[nodiscard]] std::optional<ModelId> find(const std::filesystem::path& file) const;

    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

    // The document stays at the same address for as long as the workspace lives,
    // also after replace() and undo().
    [[nodiscard]] core::Document& document(ModelId id);
    [[nodiscard]] const core::Document& document(ModelId id) const;
    [[nodiscard]] std::shared_ptr<core::Document> shared_document(ModelId id) const;

    // The absolute path of the model's file; empty if it has none.
    [[nodiscard]] const std::filesystem::path& file(ModelId id) const;

    // Problems found when the model was loaded, which did not stop loading.
    [[nodiscard]] const std::vector<std::string>& load_warnings(ModelId id) const;

    // Grows by one with every touch(), replace(), undo() and redo() that
    // changed the model. Zero for a model that has not changed since it was
    // opened.
    [[nodiscard]] std::uint64_t revision(ModelId id) const;

    // Grows with every change to any model of the workspace. A window that
    // shows a model and the models below it redraws when this differs from the
    // value it saw last, without asking each model.
    [[nodiscard]] std::uint64_t change_count() const noexcept { return changes_; }

    // True if the model differs from what was last loaded or saved.
    [[nodiscard]] bool dirty(ModelId id) const;
    [[nodiscard]] std::vector<ModelId> dirty_models() const;

    // Call after changing a model through document(): it raises the revision.
    void touch(ModelId id);

    // Sets the model back to `data` and raises the revision. Throws
    // std::exception, leaving the model unchanged, if `data` is invalid.
    void replace(ModelId id, const io::FileData& data);

    // Writes the model to its file; never throws. A model without a file gives an
    // error result.
    SaveResult save(ModelId id);

    // Writes every model that differs from its saved state. A failure does not
    // stop the others; each one has its own result.
    std::vector<SaveResult> save_dirty();

    // A source for the children of the model `id`: the files behind its
    // submodels, relative to the folder of its file (D50), with open models served
    // from memory. Null if the model has no file. It must not outlive the
    // workspace.
    [[nodiscard]] std::shared_ptr<core::ChildSource> child_source(ModelId id);

    // The same for the model in `container_file`, which need not be open.
    [[nodiscard]] std::shared_ptr<core::ChildSource> child_source_for(
        const std::filesystem::path& container_file);

    // Adds one undo step. `before` holds the state, before the command, of each
    // model the command changed. The redo steps are dropped.
    //
    // While a gesture is active (set_active_gesture) and the newest undo step
    // was recorded under the same gesture, no new step is added: the states of
    // models that the newest step does not hold yet are added to it, and the
    // states it holds stay as they are, so that one undo goes back to before the
    // first command of the gesture (#84, a slider drag). Any step recorded
    // without that gesture, and any undo or redo, ends the merging.
    void record(HistoryEntry before);

    // A new gesture id, never given before by this workspace and never 0. Windows
    // that share the workspace get different ids.
    [[nodiscard]] std::uint64_t begin_gesture() noexcept { return ++gestures_; }

    // Makes record() merge the steps made under `gesture`; nullopt (the default)
    // makes every step separate. Use Session::execute(command, gesture) rather
    // than calling this directly.
    void set_active_gesture(std::optional<std::uint64_t> gesture) noexcept {
        active_gesture_ = gesture;
    }

    [[nodiscard]] bool can_undo() const noexcept { return !undo_.empty(); }
    [[nodiscard]] bool can_redo() const noexcept { return !redo_.empty(); }

    // The models that the newest undo (or redo) step would put back; empty if
    // there is no such step.
    [[nodiscard]] std::vector<ModelId> next_undo_models() const;
    [[nodiscard]] std::vector<ModelId> next_redo_models() const;

    // Puts back the models of the newest undo (or redo) step, together, and
    // raises their revisions. Throws std::logic_error if there is no such step,
    // and std::exception if a stored state is invalid; then nothing has changed.
    void undo();
    void redo();

    // The models that windows view, each listed once. Use a ViewerLease to add a
    // window and to take it away again; the two calls below are what it uses.
    [[nodiscard]] std::vector<ModelId> viewed_models() const;
    [[nodiscard]] std::size_t add_viewer(ModelId model);
    void remove_viewer(std::size_t slot) noexcept;

private:
    struct Entry {
        std::filesystem::path file;
        std::shared_ptr<core::Document> document;
        std::vector<std::string> warnings;
        io::FileData saved;
        std::uint64_t revision{0};
    };

    [[nodiscard]] Entry& entry(ModelId id);
    [[nodiscard]] const Entry& entry(ModelId id) const;

    // Moves the newest step of `from` onto `to`, swapping each stored state with
    // the model's current one.
    void step(std::vector<HistoryEntry>& from, std::vector<HistoryEntry>& to);

    std::vector<Entry> entries_;
    std::vector<HistoryEntry> undo_;
    std::vector<HistoryEntry> redo_;
    std::uint64_t changes_{0};
    std::vector<std::optional<ModelId>> viewers_;  // one slot per window, empty when closed
    std::uint64_t gestures_{0};                    // the last gesture id given out
    std::optional<std::uint64_t> active_gesture_;  // the gesture a command runs under
    std::optional<std::uint64_t> last_gesture_;    // the gesture of the newest undo step
};

// Says that a window views `model` for as long as the lease lives. It keeps the
// workspace alive, so it can be released in any order. Movable, not copyable.
class ViewerLease {
public:
    ViewerLease() = default;
    ViewerLease(std::shared_ptr<Workspace> workspace, ModelId model);
    ~ViewerLease();

    ViewerLease(const ViewerLease&) = delete;
    ViewerLease& operator=(const ViewerLease&) = delete;
    ViewerLease(ViewerLease&& other) noexcept;
    ViewerLease& operator=(ViewerLease&& other) noexcept;

private:
    void release() noexcept;

    std::shared_ptr<Workspace> workspace_;
    std::size_t slot_{0};
};

}  // namespace ultrasimple::cmd
