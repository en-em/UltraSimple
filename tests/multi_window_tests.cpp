#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>
#include <utility>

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

Outcome bad(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' should have failed");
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

// baz.usm: h = 3. mid.usm: an instance of baz. main.usm: an instance of mid,
// x = mid.baz.h and r = 10 / mid.baz.h, which fails if h is 0. Returns main.usm
// as a session.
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
        ok(main, "param r = 10 / mid.baz.h");
        ok(main, "save");
    }
    return Session::open(dir / "main.usm");
}

// other.usm: a model that is not a submodel of main.usm.
void make_other(const std::filesystem::path& dir) {
    Session other{core::Document{}, dir / "other.usm"};
    ok(other, "param z = 1");
    ok(other, "save");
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

TEST(undo_and_redo_name_the_file_when_the_step_changed_another_model) {
    TempDir dir{"ultrasimple_window_undo_message"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    ok(window, "set h = 7");
    const Outcome undone = ok(main, "undo");
    CHECK(contains(undone.message, "Undone"));
    CHECK(contains(undone.message, "baz.usm"));
    const Outcome redone = ok(main, "redo");
    CHECK(contains(redone.message, "Redone"));
    CHECK(contains(redone.message, "baz.usm"));

    ok(main, "param q = 1");
    CHECK(ok(main, "undo").message == "Undone");
    CHECK(ok(main, "redo").message == "Redone");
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

TEST(a_command_in_one_window_is_refused_if_it_breaks_the_model_of_another_window) {
    TempDir dir{"ultrasimple_window_breaks_other"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    const Outcome outcome = bad(window, "set h = 0");
    CHECK(contains(outcome.message, "main.usm"));
    CHECK(contains(outcome.message, "another window"));
    CHECK(!main.dirty());
    CHECK(contains(ok(window, "list").message, "h = 3"));

    ok(window, "set h = 5");
    CHECK(contains(ok(main, "list").message, "x = mid.baz.h  ->  5"));
}

TEST(set_through_a_submodel_is_refused_if_it_breaks_the_model_of_another_window) {
    TempDir dir{"ultrasimple_window_set_breaks_other"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid");

    const Outcome outcome = bad(window, "set baz.h = 0");
    CHECK(contains(outcome.message, "another window"));
    CHECK(!window.dirty());
    CHECK(contains(ok(main, "list").message, "x = mid.baz.h  ->  3"));
}

TEST(a_session_that_was_moved_still_counts_as_a_window) {
    TempDir dir{"ultrasimple_window_moved"};
    Session main = make_main(dir.path);
    Session window = main.new_window("mid.baz");

    Session moved = std::move(main);
    bad(window, "set h = 0");
    CHECK(!window.dirty());
    CHECK(moved.file().filename() == "main.usm");
}

TEST(a_viewer_lease_adds_a_window_and_takes_it_away_again) {
    const std::shared_ptr<cmd::Workspace> workspace = std::make_shared<cmd::Workspace>();
    const cmd::ModelId first = workspace->adopt(core::Document{}, std::filesystem::path{});
    const cmd::ModelId second = workspace->adopt(core::Document{}, std::filesystem::path{});
    CHECK(workspace->viewed_models().empty());

    {
        cmd::ViewerLease a{workspace, first};
        CHECK(workspace->viewed_models().size() == 1);
        {
            cmd::ViewerLease b{workspace, second};
            cmd::ViewerLease c{workspace, second};
            CHECK(workspace->viewed_models().size() == 2);
            cmd::ViewerLease moved = std::move(b);
            CHECK(workspace->viewed_models().size() == 2);
        }
        CHECK(workspace->viewed_models().size() == 1);
    }
    CHECK(workspace->viewed_models().empty());
}

TEST(a_window_opens_a_model_file_that_is_not_a_submodel_by_path) {
    TempDir dir{"ultrasimple_window_path"};
    Session main = make_main(dir.path);
    make_other(dir.path);

    Session relative = main.new_window("other.usm");
    CHECK(relative.file().filename() == "other.usm");
    CHECK(relative.workspace() == main.workspace());
    CHECK(contains(ok(relative, "list").message, "z = 1"));

    Session absolute = main.new_window((dir.path / "other.usm").string());
    CHECK(absolute.viewed_model() == relative.viewed_model());
}

TEST(a_submodel_name_wins_over_a_file_of_the_same_name) {
    TempDir dir{"ultrasimple_window_name_first"};
    Session main = make_main(dir.path);
    {
        std::ofstream decoy{dir.path / "mid"};
        decoy << "not a model";
    }

    Session window = main.new_window("mid");
    CHECK(window.file().filename() == "mid.usm");
    Session deep = main.new_window("mid.baz");
    CHECK(deep.file().filename() == "baz.usm");
}

TEST(a_chain_that_fails_falls_back_to_a_file_only_if_one_is_there) {
    TempDir dir{"ultrasimple_window_chain_fails"};
    Session main = make_main(dir.path);

    bool refused = false;
    std::string message;
    try {
        Session window = main.new_window("mid.nothing");
    } catch (const std::exception& error) {
        refused = true;
        message = error.what();
    }
    CHECK(refused);
    CHECK(contains(message, "nothing"));
}

TEST(a_name_that_is_neither_a_submodel_nor_a_file_gives_no_window) {
    TempDir dir{"ultrasimple_window_bad_path"};
    Session main = make_main(dir.path);

    for (const char* what : {"nothing", "x", "missing.usm", ""}) {
        bool refused = false;
        try {
            Session window = main.new_window(what);
        } catch (const std::exception&) {
            refused = true;
        }
        CHECK(refused);
    }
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
