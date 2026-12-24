#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#include "cmd/workspace.hpp"
#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/uuid.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::ModelId;
using cmd::Workspace;
using core::Document;
using core::ModelEvaluator;
using core::Uuid;

namespace {

namespace fs = std::filesystem;

// A folder that exists for the length of one test.
struct TempDir {
    fs::path path;

    TempDir()
        : path(fs::temp_directory_path() / ("ultrasimple_ws_" + Uuid::generate().str())) {
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code error;
        fs::remove_all(path, error);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

void write_model(const fs::path& file, const Document& document) {
    io::write_text_file_atomic(file, io::to_json_text(io::snapshot(document)));
}

Uuid add_sub(Document& document, const std::string& name, const std::string& path) {
    return document.add_submodel(name, path, document.resolve_or_throw("origin"));
}

// Changes one parameter and records the step, the way a command does.
void edit_parameter(Workspace& workspace, ModelId id, const Uuid& parameter,
                    const std::string& source) {
    Workspace::HistoryEntry before;
    before.push_back({id, io::snapshot(workspace.document(id))});
    workspace.document(id).parameter(parameter)->set_source(source);
    workspace.touch(id);
    workspace.record(std::move(before));
}

}  // namespace

TEST(the_same_file_reached_by_two_paths_is_one_entry) {
    TempDir dir;
    Document model;
    model.add_parameter("k", "4");
    write_model(dir.path / "a.usm", model);

    Workspace workspace;
    const ModelId first = workspace.open(dir.path / "a.usm");
    const ModelId second = workspace.open(dir.path / "." / "a.usm");
    CHECK(first == second);
    CHECK(workspace.size() == 1);
    CHECK(workspace.find(dir.path / "a.usm").has_value());
    CHECK(!workspace.find(dir.path / "b.usm").has_value());
    CHECK(!workspace.dirty(first));
    CHECK(workspace.revision(first) == 0);
}

TEST(an_unsaved_edit_of_a_child_is_seen_by_its_container) {
    TempDir dir;
    Document child;
    const Uuid k = child.add_parameter("k", "4");
    write_model(dir.path / "child.usm", child);
    Document top;
    add_sub(top, "c", "child.usm");
    top.add_parameter("x", "c.k");
    write_model(dir.path / "top.usm", top);

    Workspace workspace;
    const ModelId top_id = workspace.open(dir.path / "top.usm");
    const ModelId child_id = workspace.open(dir.path / "child.usm");
    workspace.document(child_id).parameter(k)->set_source("9");
    workspace.touch(child_id);

    const std::shared_ptr<core::ChildSource> source = workspace.child_source(top_id);
    ModelEvaluator evaluator(workspace.document(top_id), source.get());
    CHECK(evaluator.evaluate().ok());
    const Uuid x = workspace.document(top_id).resolve_or_throw("x");
    CHECK_NEAR(evaluator.parameter_value(x).value(), 9.0, 1e-12);
}

TEST(a_model_that_is_not_open_is_read_from_disk) {
    TempDir dir;
    Document child;
    child.add_parameter("k", "4");
    write_model(dir.path / "child.usm", child);
    Document top;
    add_sub(top, "c", "child.usm");
    top.add_parameter("x", "c.k");
    write_model(dir.path / "top.usm", top);

    Workspace workspace;
    const ModelId top_id = workspace.open(dir.path / "top.usm");
    const std::shared_ptr<core::ChildSource> source = workspace.child_source(top_id);
    ModelEvaluator evaluator(workspace.document(top_id), source.get());
    CHECK(evaluator.evaluate().ok());
    const Uuid x = workspace.document(top_id).resolve_or_throw("x");
    CHECK_NEAR(evaluator.parameter_value(x).value(), 4.0, 1e-12);
    CHECK(workspace.size() == 1);
}

TEST(an_unsaved_edit_two_levels_down_is_seen_through_a_closed_middle_model) {
    TempDir dir;
    Document inner;
    const Uuid k = inner.add_parameter("k", "5");
    write_model(dir.path / "inner.usm", inner);
    Document mid;
    add_sub(mid, "inner", "inner.usm");
    mid.add_parameter("z", "inner.k * 2");
    write_model(dir.path / "mid.usm", mid);
    Document top;
    add_sub(top, "mid", "mid.usm");
    top.add_parameter("x", "mid.z");
    write_model(dir.path / "top.usm", top);

    Workspace workspace;
    const ModelId top_id = workspace.open(dir.path / "top.usm");
    const ModelId inner_id = workspace.open(dir.path / "inner.usm");
    workspace.document(inner_id).parameter(k)->set_source("8");
    workspace.touch(inner_id);

    const std::shared_ptr<core::ChildSource> source = workspace.child_source(top_id);
    ModelEvaluator evaluator(workspace.document(top_id), source.get());
    CHECK(evaluator.evaluate().ok());
    const Uuid x = workspace.document(top_id).resolve_or_throw("x");
    CHECK_NEAR(evaluator.parameter_value(x).value(), 16.0, 1e-12);
}

TEST(a_changed_model_is_dirty_and_save_writes_only_the_changed_ones) {
    TempDir dir;
    Document child;
    const Uuid k = child.add_parameter("k", "4");
    write_model(dir.path / "child.usm", child);
    Document top;
    top.add_parameter("p", "1");
    write_model(dir.path / "top.usm", top);

    Workspace workspace;
    const ModelId top_id = workspace.open(dir.path / "top.usm");
    const ModelId child_id = workspace.open(dir.path / "child.usm");
    workspace.document(child_id).parameter(k)->set_source("9");
    workspace.touch(child_id);

    CHECK(workspace.revision(child_id) == 1);
    CHECK(workspace.revision(top_id) == 0);
    CHECK(workspace.dirty(child_id));
    CHECK(!workspace.dirty(top_id));
    CHECK(workspace.dirty_models().size() == 1);
    CHECK(workspace.dirty_models().front() == child_id);

    const auto results = workspace.save_dirty();
    CHECK(results.size() == 1);
    CHECK(results.front().ok());
    CHECK(results.front().model == child_id);
    CHECK(!workspace.dirty(child_id));
    CHECK(workspace.dirty_models().empty());

    Workspace again;
    const ModelId reopened = again.open(dir.path / "child.usm");
    CHECK(again.document(reopened).parameter(k)->source() == "9");
}

TEST(replace_sets_a_model_back_and_keeps_its_address) {
    TempDir dir;
    Document model;
    const Uuid k = model.add_parameter("k", "4");
    write_model(dir.path / "a.usm", model);

    Workspace workspace;
    const ModelId id = workspace.open(dir.path / "a.usm");
    const io::FileData before = io::snapshot(workspace.document(id));
    const Document* address = &workspace.document(id);

    workspace.document(id).parameter(k)->set_source("7");
    workspace.touch(id);
    CHECK(workspace.dirty(id));

    workspace.replace(id, before);
    CHECK(!workspace.dirty(id));
    CHECK(workspace.revision(id) == 2);
    CHECK(&workspace.document(id) == address);
    CHECK(workspace.document(id).parameter(k)->source() == "4");
}

TEST(a_model_without_a_file_cannot_be_saved_and_has_no_child_source) {
    Workspace workspace;
    Document model;
    model.add_parameter("k", "4");
    const ModelId id = workspace.adopt(std::move(model), fs::path());
    CHECK(workspace.file(id).empty());
    CHECK(!workspace.save(id).ok());
    CHECK(workspace.child_source(id) == nullptr);
    CHECK(!workspace.find(fs::path()).has_value());
}

TEST(a_child_file_that_is_missing_comes_back_with_a_problem) {
    TempDir dir;
    Document top;
    const Uuid sub = add_sub(top, "c", "missing.usm");
    write_model(dir.path / "top.usm", top);

    Workspace workspace;
    const ModelId top_id = workspace.open(dir.path / "top.usm");
    const std::shared_ptr<core::ChildSource> source = workspace.child_source(top_id);
    const core::LoadedChild loaded = source->load(*workspace.document(top_id).submodel(sub));
    CHECK(!loaded.ok());
    CHECK(!loaded.problem.empty());
}

TEST(undo_and_redo_put_back_all_the_models_of_one_step_together) {
    TempDir dir;
    Document first;
    const Uuid ka = first.add_parameter("k", "1");
    write_model(dir.path / "a.usm", first);
    Document second;
    const Uuid kb = second.add_parameter("k", "2");
    write_model(dir.path / "b.usm", second);

    Workspace workspace;
    const ModelId a = workspace.open(dir.path / "a.usm");
    const ModelId b = workspace.open(dir.path / "b.usm");

    Workspace::HistoryEntry before;
    before.push_back({a, io::snapshot(workspace.document(a))});
    before.push_back({b, io::snapshot(workspace.document(b))});
    workspace.document(a).parameter(ka)->set_source("10");
    workspace.document(b).parameter(kb)->set_source("20");
    workspace.touch(a);
    workspace.touch(b);
    workspace.record(std::move(before));
    CHECK(workspace.can_undo());
    CHECK(!workspace.can_redo());

    workspace.undo();
    CHECK(workspace.document(a).parameter(ka)->source() == "1");
    CHECK(workspace.document(b).parameter(kb)->source() == "2");
    CHECK(!workspace.can_undo());
    CHECK(workspace.can_redo());
    CHECK(workspace.revision(a) == 2);
    CHECK(workspace.revision(b) == 2);
    CHECK(!workspace.dirty(a));
    CHECK(!workspace.dirty(b));

    workspace.redo();
    CHECK(workspace.document(a).parameter(ka)->source() == "10");
    CHECK(workspace.document(b).parameter(kb)->source() == "20");
    CHECK(workspace.can_undo());
    CHECK(!workspace.can_redo());
}

TEST(a_new_change_drops_the_redo_steps) {
    Workspace workspace;
    Document model;
    const Uuid k = model.add_parameter("k", "1");
    const ModelId id = workspace.adopt(std::move(model), fs::path());

    edit_parameter(workspace, id, k, "2");
    workspace.undo();
    CHECK(workspace.can_redo());

    edit_parameter(workspace, id, k, "3");
    CHECK(!workspace.can_redo());
    CHECK(workspace.can_undo());
    CHECK(workspace.document(id).parameter(k)->source() == "3");
}

TEST(undo_and_redo_without_a_step_throw_and_change_nothing) {
    Workspace workspace;
    Document model;
    const Uuid k = model.add_parameter("k", "1");
    const ModelId id = workspace.adopt(std::move(model), fs::path());

    bool undo_threw = false;
    try {
        workspace.undo();
    } catch (const std::logic_error&) {
        undo_threw = true;
    }
    bool redo_threw = false;
    try {
        workspace.redo();
    } catch (const std::logic_error&) {
        redo_threw = true;
    }
    CHECK(undo_threw);
    CHECK(redo_threw);
    CHECK(workspace.revision(id) == 0);
    CHECK(workspace.document(id).parameter(k)->source() == "1");
}
