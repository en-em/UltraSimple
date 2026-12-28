#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

#include "cmd/session.hpp"
#include "core/document.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;

namespace {

Outcome ok(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
    return outcome;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name) {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        std::filesystem::create_directories(path);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

// baz.usm: h = 3. mid.usm: an instance of baz. main.usm: an instance of mid and
// x = mid.baz.h. Returns main.usm as a session.
Session make_main(const std::filesystem::path& dir) {
    {
        Session baz{core::Document{}, dir / "baz.usm"};
        ok(baz, "param h = 3");
        ok(baz, "save");
    }
    {
        Session mid{core::Document{}, dir / "mid.usm"};
        ok(mid, "sub baz");
        ok(mid, "save");
    }
    {
        Session main{core::Document{}, dir / "main.usm"};
        ok(main, "sub mid");
        ok(main, "param x = mid.baz.h");
        ok(main, "save");
    }
    return Session::open(dir / "main.usm");
}

}  // namespace

TEST(a_new_window_views_the_submodel_and_shares_the_workspace) {
    TempDir dir{"ultrasimple_window_views"};
    Session main = make_main(dir.path);

    Session window = main.new_window("mid.baz");
    CHECK(window.workspace() == main.workspace());
    CHECK(window.viewed_model() != main.viewed_model());
    CHECK(window.is_viewing_active());
    CHECK(window.file().filename() == "baz.usm");
    CHECK(main.file().filename() == "main.usm");
    CHECK(contains(ok(window, "list").message, "h = 3"));
}

TEST(an_edit_in_one_window_is_seen_by_the_other_before_anything_is_saved) {
    TempDir dir{"ultrasimple_window_shared_edit"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    CHECK(!main.dirty());
    ok(window, "set h = 7");
    CHECK(main.dirty());
    CHECK(window.dirty());
    CHECK(contains(ok(main, "list").message, "x = mid.baz.h  ->  7"));
    CHECK(main.unsaved_files().size() == 1);
}

TEST(the_undo_history_is_shared_between_windows) {
    TempDir dir{"ultrasimple_window_shared_undo"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    ok(window, "set h = 7");
    ok(main, "undo");
    CHECK(!main.dirty());
    CHECK(contains(ok(window, "list").message, "h = 3"));
    ok(window, "redo");
    CHECK(contains(ok(main, "list").message, "x = mid.baz.h  ->  7"));
}

TEST(save_in_one_window_writes_the_models_changed_in_another) {
    TempDir dir{"ultrasimple_window_shared_save"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    ok(window, "set h = 7");
    ok(main, "save");
    CHECK(!window.dirty());
    Session on_disk = Session::open(dir.path / "baz.usm");
    CHECK(contains(ok(on_disk, "list").message, "h = 7"));
}

TEST(the_change_count_grows_with_accepted_edits_and_undo_only) {
    TempDir dir{"ultrasimple_window_change_count"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");
    const std::shared_ptr<cmd::Workspace> workspace = main.workspace();

    const std::uint64_t start = workspace->change_count();
    ok(window, "set h = 7");
    const std::uint64_t edited = workspace->change_count();
    CHECK(edited > start);

    ok(main, "list");
    ok(window, "list");
    CHECK(workspace->change_count() == edited);

    ok(main, "undo");
    CHECK(workspace->change_count() > edited);
}

TEST(edit_in_a_window_resolves_names_from_the_model_that_window_views) {
    TempDir dir{"ultrasimple_window_edit_path"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid");

    const Outcome outcome = ok(window, "edit baz");
    CHECK(contains(outcome.message, "baz.usm"));
    CHECK(contains(outcome.message, "viewing mid.usm"));
    CHECK(!window.is_viewing_active());
    CHECK(main.is_viewing_active());

    cmd::Outcome refused = window.execute_line("edit mid.baz");
    CHECK(!refused.ok);
}

TEST(a_path_that_is_not_a_submodel_gives_no_window) {
    TempDir dir{"ultrasimple_window_bad_path"};
    Session main = make_main(dir.path);

    bool refused = false;
    try {
        Session window = main.new_window("nothing");
    } catch (const std::exception&) {
        refused = true;
    }
    CHECK(refused);

    refused = false;
    try {
        Session window = main.new_window("x");
    } catch (const std::exception&) {
        refused = true;
    }
    CHECK(refused);
}

TEST(attach_needs_a_workspace_and_an_open_model) {
    bool refused = false;
    try {
        Session window = Session::attach(nullptr, 0);
    } catch (const std::exception&) {
        refused = true;
    }
    CHECK(refused);

    refused = false;
    try {
        Session window = Session::attach(std::make_shared<cmd::Workspace>(), 3);
    } catch (const std::exception&) {
        refused = true;
    }
    CHECK(refused);
}
