#include "cmd/workspace.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "cmd/submodel_check.hpp"
#include "cmd/submodel_path.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// The path as an absolute path. weakly_canonical leaves a relative path that does
// not exist yet relative on some platforms, so the path is made absolute first.
std::filesystem::path absolute_path(const std::filesystem::path& file) {
    if (file.empty()) {
        return {};
    }
    std::error_code error;
    const std::filesystem::path made_absolute = std::filesystem::absolute(file, error);
    if (error) {
        return file;
    }
    error.clear();
    const std::filesystem::path full = std::filesystem::weakly_canonical(made_absolute, error);
    return error ? made_absolute : full;
}

// Serves the files behind the submodels of one model. An instance whose file is
// open in the workspace comes from memory, so an unsaved edit of a child is
// seen by its container; any other file is read from disk. The child's own
// source works the same way from the child's file.
class WorkspaceChildSource : public core::ChildSource {
public:
    WorkspaceChildSource(Workspace& workspace, std::filesystem::path container_file)
        : workspace_(&workspace), container_(std::move(container_file)) {}

    [[nodiscard]] core::LoadedChild load(const core::Submodel& instance) override {
        core::LoadedChild result;
        try {
            const std::filesystem::path file =
                resolve_submodel_path(container_.parent_path(), instance.path());
            result.file_label = file.filename().string();

            // The same checks as for a file on disk: a missing file, one that is
            // not a model, or an include loop makes the instance unresolved. They
            // see the models that are open, with their unsaved edits.
            const std::string problem = submodel_problem(container_, instance.path(), workspace_);
            if (!problem.empty()) {
                result.problem = problem;
                return result;
            }

            if (const std::optional<ModelId> open = workspace_->find(file)) {
                result.document = workspace_->shared_document(*open);
            } else {
                io::LoadResult loaded =
                    io::build_document(io::parse_json_text(io::read_text_file(file)));
                result.document = std::make_shared<core::Document>(std::move(loaded.document));
            }
            result.source = std::make_shared<WorkspaceChildSource>(*workspace_, file);
        } catch (const std::exception& error) {
            result.document.reset();
            result.source.reset();
            result.problem = error.what();
        }
        return result;
    }

private:
    Workspace* workspace_;
    std::filesystem::path container_;
};

}  // namespace

Workspace::Entry& Workspace::entry(ModelId id) {
    if (id >= entries_.size()) {
        throw std::out_of_range("no such model in the workspace");
    }
    return entries_[id];
}

const Workspace::Entry& Workspace::entry(ModelId id) const {
    if (id >= entries_.size()) {
        throw std::out_of_range("no such model in the workspace");
    }
    return entries_[id];
}

ModelId Workspace::open(const std::filesystem::path& file) {
    const std::filesystem::path absolute = absolute_path(file);
    if (const std::optional<ModelId> found = find(absolute)) {
        return *found;
    }
    io::LoadResult loaded = io::build_document(io::parse_json_text(io::read_text_file(absolute)));

    Entry added;
    added.file = absolute;
    added.document = std::make_shared<core::Document>(std::move(loaded.document));
    added.warnings = std::move(loaded.warnings);
    added.saved = io::snapshot(*added.document);
    entries_.push_back(std::move(added));
    return entries_.size() - 1;
}

ModelId Workspace::adopt(core::Document document, const std::filesystem::path& file) {
    Entry added;
    added.file = absolute_path(file);
    added.document = std::make_shared<core::Document>(std::move(document));
    added.saved = io::snapshot(*added.document);
    entries_.push_back(std::move(added));
    return entries_.size() - 1;
}

std::optional<ModelId> Workspace::find(const std::filesystem::path& file) const {
    if (file.empty()) {
        return std::nullopt;
    }
    for (ModelId id = 0; id < entries_.size(); ++id) {
        if (!entries_[id].file.empty() && same_file(entries_[id].file, file)) {
            return id;
        }
    }
    return std::nullopt;
}

core::Document& Workspace::document(ModelId id) { return *entry(id).document; }

const core::Document& Workspace::document(ModelId id) const { return *entry(id).document; }

std::shared_ptr<core::Document> Workspace::shared_document(ModelId id) const {
    return entry(id).document;
}

const std::filesystem::path& Workspace::file(ModelId id) const { return entry(id).file; }

const std::vector<std::string>& Workspace::load_warnings(ModelId id) const {
    return entry(id).warnings;
}

std::uint64_t Workspace::revision(ModelId id) const { return entry(id).revision; }

bool Workspace::dirty(ModelId id) const {
    const Entry& item = entry(id);
    return !(io::snapshot(*item.document) == item.saved);
}

std::vector<ModelId> Workspace::dirty_models() const {
    std::vector<ModelId> result;
    for (ModelId id = 0; id < entries_.size(); ++id) {
        if (dirty(id)) {
            result.push_back(id);
        }
    }
    return result;
}

void Workspace::touch(ModelId id) {
    ++entry(id).revision;
    ++changes_;
}

void Workspace::replace(ModelId id, const io::FileData& data) {
    Entry& item = entry(id);
    io::LoadResult loaded = io::build_document(data);
    *item.document = std::move(loaded.document);
    ++item.revision;
    ++changes_;
}

SaveResult Workspace::save(ModelId id) {
    Entry& item = entry(id);
    SaveResult result;
    result.model = id;
    result.file = item.file;
    if (item.file.empty()) {
        result.error = "there is no file to save to";
        return result;
    }
    try {
        io::FileData data = io::snapshot(*item.document);
        io::write_text_file_atomic(item.file, io::to_json_text(data));
        item.saved = std::move(data);
    } catch (const std::exception& error) {
        result.error = error.what();
    }
    return result;
}

std::vector<SaveResult> Workspace::save_dirty() {
    std::vector<SaveResult> results;
    for (const ModelId id : dirty_models()) {
        results.push_back(save(id));
    }
    return results;
}

std::shared_ptr<core::ChildSource> Workspace::child_source(ModelId id) {
    const Entry& item = entry(id);
    if (item.file.empty()) {
        return nullptr;
    }
    return std::make_shared<WorkspaceChildSource>(*this, item.file);
}

std::shared_ptr<core::ChildSource> Workspace::child_source_for(
    const std::filesystem::path& container_file) {
    if (container_file.empty()) {
        return nullptr;
    }
    return std::make_shared<WorkspaceChildSource>(*this, absolute_path(container_file));
}

void Workspace::record(HistoryEntry before) {
    redo_.clear();

    // The same gesture as the newest step: keep that step, and add only the
    // models it does not hold yet. Its states are the earliest ones.
    if (active_gesture_.has_value() && last_gesture_ == active_gesture_ && !undo_.empty()) {
        HistoryEntry& newest = undo_.back();
        for (ModelState& state : before) {
            const bool held = std::any_of(newest.begin(), newest.end(),
                                          [&state](const ModelState& other) {
                                              return other.model == state.model;
                                          });
            if (!held) {
                newest.push_back(std::move(state));
            }
        }
        return;
    }

    undo_.push_back(std::move(before));
    last_gesture_ = active_gesture_;
}

std::vector<ModelId> Workspace::next_undo_models() const {
    std::vector<ModelId> result;
    if (!undo_.empty()) {
        for (const ModelState& state : undo_.back()) {
            result.push_back(state.model);
        }
    }
    return result;
}

std::vector<ModelId> Workspace::next_redo_models() const {
    std::vector<ModelId> result;
    if (!redo_.empty()) {
        for (const ModelState& state : redo_.back()) {
            result.push_back(state.model);
        }
    }
    return result;
}

void Workspace::step(std::vector<HistoryEntry>& from, std::vector<HistoryEntry>& to) {
    const HistoryEntry& stored = from.back();

    // Everything that can fail happens before the first model is touched. The
    // rebuilt documents are held by pointer: a vector of Document values would
    // copy them where its move is not noexcept (MSVC), and a Document cannot be
    // copied.
    std::vector<std::unique_ptr<core::Document>> rebuilt;
    rebuilt.reserve(stored.size());
    HistoryEntry now;
    for (const ModelState& state : stored) {
        const Entry& item = entry(state.model);
        io::LoadResult loaded = io::build_document(state.data);
        rebuilt.push_back(std::make_unique<core::Document>(std::move(loaded.document)));
        now.push_back({state.model, io::snapshot(*item.document)});
    }

    for (std::size_t i = 0; i < stored.size(); ++i) {
        Entry& item = entry(stored[i].model);
        *item.document = std::move(*rebuilt[i]);
        ++item.revision;
    }
    ++changes_;
    // An undo or a redo ends the gesture: what is recorded next is a new step.
    last_gesture_.reset();
    to.push_back(std::move(now));
    from.pop_back();
}

void Workspace::undo() {
    if (undo_.empty()) {
        throw std::logic_error("nothing to undo");
    }
    step(undo_, redo_);
}

void Workspace::redo() {
    if (redo_.empty()) {
        throw std::logic_error("nothing to redo");
    }
    step(redo_, undo_);
}

std::vector<ModelId> Workspace::viewed_models() const {
    std::vector<ModelId> result;
    for (const std::optional<ModelId>& slot : viewers_) {
        if (slot.has_value() && std::find(result.begin(), result.end(), *slot) == result.end()) {
            result.push_back(*slot);
        }
    }
    return result;
}

std::size_t Workspace::add_viewer(ModelId model) {
    static_cast<void>(entry(model));  // throws if there is no such model
    for (std::size_t i = 0; i < viewers_.size(); ++i) {
        if (!viewers_[i].has_value()) {
            viewers_[i] = model;
            return i;
        }
    }
    viewers_.push_back(model);
    return viewers_.size() - 1;
}

void Workspace::remove_viewer(std::size_t slot) noexcept {
    if (slot < viewers_.size()) {
        viewers_[slot].reset();
    }
}

ViewerLease::ViewerLease(std::shared_ptr<Workspace> workspace, ModelId model)
    : workspace_(std::move(workspace)) {
    if (workspace_ != nullptr) {
        slot_ = workspace_->add_viewer(model);
    }
}

ViewerLease::~ViewerLease() { release(); }

ViewerLease::ViewerLease(ViewerLease&& other) noexcept
    : workspace_(std::move(other.workspace_)), slot_(other.slot_) {
    other.workspace_.reset();
}

ViewerLease& ViewerLease::operator=(ViewerLease&& other) noexcept {
    if (this != &other) {
        release();
        workspace_ = std::move(other.workspace_);
        slot_ = other.slot_;
        other.workspace_.reset();
    }
    return *this;
}

void ViewerLease::release() noexcept {
    if (workspace_ != nullptr) {
        workspace_->remove_viewer(slot_);
        workspace_.reset();
    }
}

}  // namespace ultrasimple::cmd
