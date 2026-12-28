#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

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

// baz.usm: h = 3, d = h * 2 and a box b.
void make_baz(const std::filesystem::path& dir) {
    Session baz(core::Document(), dir / "baz.usm");
    ok(baz, "param h = 3");
    ok(baz, "param d = h * 2");
    ok(baz, "box b size=(2, 3, 4)");
    ok(baz, "save");
}

// mid.usm: an instance of baz and z = baz.h * 2.
void make_mid(const std::filesystem::path& dir) {
    Session mid(core::Document(), dir / "mid.usm");
    ok(mid, "sub baz");
    ok(mid, "param z = baz.h * 2");
    ok(mid, "save");
}

// main.usm: an instance of mid, x = mid.baz.h and y = mid.z.
Session make_main(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "sub mid");
    ok(session, "param x = mid.baz.h");
    ok(session, "param y = mid.z");
    ok(session, "save");
    return session;
}

}  // namespace

TEST(a_new_session_views_and_edits_the_same_model) {
    TempDir dir("ultrasimple_active_new");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    CHECK(session.is_viewing_active());
    CHECK(session.file() == session.active_file());
}

TEST(edit_makes_a_submodel_active_and_the_view_stays) {
    TempDir dir("ultrasimple_active_switch");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = ok(session, "edit mid");
    CHECK(contains(outcome.message, "Now editing mid.usm (viewing main.usm)"));
    CHECK(!session.is_viewing_active());
    CHECK(session.file().filename() == "main.usm");
    CHECK(session.active_file().filename() == "mid.usm");
    CHECK(session.document().resolve("x").has_value());
    CHECK(!session.active_document().resolve("x").has_value());
}

TEST(edit_without_a_path_makes_the_viewed_model_active_again) {
    TempDir dir("ultrasimple_active_back");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid");
    const Outcome outcome = ok(session, "edit");
    CHECK(contains(outcome.message, "Now editing main.usm"));
    CHECK(!contains(outcome.message, "viewing"));
    CHECK(session.is_viewing_active());
    CHECK(session.active_document().resolve("x").has_value());
}

TEST(editing_the_model_that_is_already_active_is_not_an_error) {
    TempDir dir("ultrasimple_active_twice");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit");
    ok(session, "edit mid");
    const Outcome again = ok(session, "edit mid");
    CHECK(contains(again.message, "mid.usm"));
}

TEST(edit_follows_a_path_through_two_submodels) {
    TempDir dir("ultrasimple_active_two_levels");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = ok(session, "edit mid.baz");
    CHECK(contains(outcome.message, "Now editing baz.usm (viewing main.usm)"));
    CHECK(session.active_document().resolve("h").has_value());
}

TEST(commands_act_on_the_active_model_and_the_viewed_one_is_untouched) {
    TempDir dir("ultrasimple_active_commands");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid");
    ok(session, "param q = 1");
    CHECK(session.active_document().resolve("q").has_value());
    CHECK(!session.document().resolve("q").has_value());
    CHECK(contains(ok(session, "list").message, "q = 1"));

    ok(session, "edit");
    CHECK(!contains(ok(session, "list").message, "q = 1"));
}

TEST(an_edit_of_the_active_model_is_seen_by_the_viewed_one_before_save) {
    TempDir dir("ultrasimple_active_unsaved");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    CHECK(!session.dirty());

    ok(session, "edit mid.baz");
    ok(session, "set h = 10");
    CHECK(session.dirty());
    ok(session, "edit");
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  10"));
    CHECK(contains(ok(session, "list").message, "y = mid.z  ->  20"));

    Session on_disk = Session::open(dir.path / "baz.usm");
    CHECK(contains(ok(on_disk, "list").message, "h = 3"));
}

TEST(save_writes_the_model_that_was_edited_as_the_active_one) {
    TempDir dir("ultrasimple_active_save");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid.baz");
    ok(session, "set h = 10");
    const std::vector<std::string> unsaved = session.unsaved_files();
    CHECK(unsaved.size() == 1);
    if (unsaved.size() == 1) {
        CHECK(unsaved.front() == "baz.usm");
    }

    const Outcome saved = ok(session, "save");
    CHECK(contains(saved.message, "baz.usm"));
    CHECK(!session.dirty());
    Session on_disk = Session::open(dir.path / "baz.usm");
    CHECK(contains(ok(on_disk, "list").message, "h = 10"));
}

TEST(undo_and_redo_work_across_an_edit_of_the_active_model) {
    TempDir dir("ultrasimple_active_undo");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid.baz");
    ok(session, "set h = 10");
    ok(session, "edit");
    ok(session, "undo");
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  3"));

    ok(session, "redo");
    CHECK(session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  10"));
}

TEST(the_working_coordinate_system_is_kept_per_model) {
    TempDir dir("ultrasimple_active_use");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid");
    ok(session, "cs arm");
    ok(session, "use arm");
    ok(session, "box b1");

    ok(session, "edit");
    ok(session, "box b2");
    CHECK(!contains(ok(session, "list").message, "b2 (box) in arm"));

    ok(session, "edit mid");
    ok(session, "box b3");
    const std::string listing = ok(session, "list").message;
    CHECK(contains(listing, "b1 (box) in arm"));
    CHECK(contains(listing, "b3 (box) in arm"));
}

TEST(a_path_through_an_unresolved_submodel_is_an_error_and_changes_nothing) {
    TempDir dir("ultrasimple_active_unresolved");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    std::error_code error;
    std::filesystem::remove(dir.path / "mid.usm", error);

    const Outcome outcome = bad(session, "edit mid");
    CHECK(contains(outcome.message, "unresolved"));
    CHECK(contains(outcome.message, "'mid'"));
    CHECK(session.is_viewing_active());
}

TEST(a_name_that_is_not_a_submodel_is_an_error_that_says_what_it_is) {
    TempDir dir("ultrasimple_active_notsub");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = bad(session, "edit x");
    CHECK(contains(outcome.message, "parameter"));
    CHECK(contains(outcome.message, "not a submodel"));
    CHECK(session.is_viewing_active());

    bad(session, "edit nothing");
    bad(session, "edit mid.nothing");
    CHECK(session.is_viewing_active());
}

TEST(a_failed_edit_leaves_the_active_model_where_it_was) {
    TempDir dir("ultrasimple_active_failed");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid");
    bad(session, "edit mid.nothing");
    CHECK(!session.is_viewing_active());
    CHECK(session.active_file().filename() == "mid.usm");
}

TEST(a_model_without_a_file_cannot_reach_a_submodel) {
    Session session{core::Document{}, std::filesystem::path{}};
    const Outcome outcome = bad(session, "edit foo");
    CHECK(contains(outcome.message, "no file"));
    CHECK(session.is_viewing_active());
    ok(session, "edit");
}
