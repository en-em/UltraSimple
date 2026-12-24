#include <filesystem>
#include <string>
#include <system_error>

#include "cmd/session.hpp"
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

Session make_empty_main(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "save");
    return session;
}

}  // namespace

TEST(a_grandchild_is_edited_through_two_levels_and_the_container_sees_it) {
    TempDir dir("ultrasimple_setsub_grandchild");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = ok(session, "set mid.baz.h = 10");
    CHECK(contains(outcome.message, "baz.usm changed; used once in this model"));
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = mid.baz.h  ->  10"));
    CHECK(contains(listing.message, "y = mid.z  ->  20"));
}

TEST(a_middle_model_is_edited_with_one_level) {
    TempDir dir("ultrasimple_setsub_middle");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = ok(session, "set mid.z = 5");
    CHECK(contains(outcome.message, "mid.usm changed; used once in this model"));
    CHECK(contains(ok(session, "list").message, "y = mid.z  ->  5"));
}

TEST(an_unsaved_edit_is_seen_by_list_but_the_file_on_disk_is_not_changed) {
    TempDir dir("ultrasimple_setsub_unsaved");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    CHECK(!session.dirty());

    ok(session, "set mid.baz.h = 10");
    CHECK(session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  10"));

    Session on_disk = Session::open(dir.path / "baz.usm");
    CHECK(contains(ok(on_disk, "list").message, "h = 3"));
}

TEST(save_writes_the_edited_model_and_another_container_of_it_sees_the_value) {
    TempDir dir("ultrasimple_setsub_save");
    make_baz(dir.path);
    make_mid(dir.path);
    {
        Session other(core::Document(), dir.path / "other.usm");
        ok(other, "sub baz");
        ok(other, "param w = baz.h");
        ok(other, "save");
    }
    Session session = make_main(dir.path);
    ok(session, "set mid.baz.h = 10");

    const Outcome saved = ok(session, "save");
    CHECK(contains(saved.message, "baz.usm"));
    CHECK(!contains(saved.message, "mid.usm"));
    CHECK(!session.dirty());

    Session other = Session::open(dir.path / "other.usm");
    CHECK(contains(ok(other, "list").message, "w = baz.h  ->  10"));
}

TEST(names_in_the_value_are_looked_up_in_the_model_that_is_edited) {
    TempDir dir("ultrasimple_setsub_param1");
    {
        Session baz(core::Document(), dir.path / "baz.usm");
        ok(baz, "param h = 3");
        ok(baz, "param p1 = 5");
        ok(baz, "save");
    }
    Session session = make_empty_main(dir.path);
    ok(session, "sub baz");
    ok(session, "param x = baz.h");

    ok(session, "set baz.h = p1 + 1");
    CHECK(contains(ok(session, "list").message, "x = baz.h  ->  6"));
}

TEST(a_name_that_only_this_model_has_is_an_error_naming_the_file_and_changes_nothing) {
    TempDir dir("ultrasimple_setsub_unknown");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param top = 7");
    ok(session, "save");
    CHECK(!session.dirty());

    const Outcome outcome = bad(session, "set mid.baz.h = top");
    CHECK(contains(outcome.message, "baz.usm"));
    CHECK(contains(outcome.message, "top"));
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  3"));
}

TEST(an_edit_that_makes_the_edited_model_fail_changes_nothing_anywhere) {
    TempDir dir("ultrasimple_setsub_cycle");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    CHECK(!session.dirty());

    bad(session, "set mid.baz.h = d");
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  3"));
}

TEST(two_instances_of_one_file_both_change_and_the_message_counts_them) {
    TempDir dir("ultrasimple_setsub_twice");
    make_baz(dir.path);
    Session session = make_empty_main(dir.path);
    ok(session, "sub a baz.usm");
    ok(session, "sub b baz.usm");
    ok(session, "param s = a.h + b.h");

    const Outcome outcome = ok(session, "set a.h = 10");
    CHECK(contains(outcome.message, "baz.usm changed; used 2 times in this model"));
    CHECK(contains(ok(session, "list").message, "s = a.h + b.h  ->  20"));
}

TEST(the_same_file_reached_by_two_paths_is_one_model) {
    TempDir dir("ultrasimple_setsub_paths");
    make_baz(dir.path);
    Session session = make_empty_main(dir.path);
    ok(session, "sub a baz.usm");
    ok(session, "sub b ../" + dir.path.filename().string() + "/baz.usm");
    ok(session, "param s = a.h + b.h");

    const Outcome outcome = ok(session, "set a.h = 10");
    CHECK(contains(outcome.message, "used 2 times in this model"));
    CHECK(contains(ok(session, "list").message, "s = a.h + b.h  ->  20"));
}

TEST(undo_and_redo_restore_the_edited_model) {
    TempDir dir("ultrasimple_setsub_undo");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "set mid.baz.h = 10");
    CHECK(session.dirty());
    ok(session, "undo");
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  3"));

    ok(session, "redo");
    CHECK(session.dirty());
    CHECK(contains(ok(session, "list").message, "x = mid.baz.h  ->  10"));
}

TEST(a_path_through_an_unresolved_submodel_is_an_error) {
    TempDir dir("ultrasimple_setsub_unresolved");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    std::error_code error;
    std::filesystem::remove(dir.path / "mid.usm", error);

    const Outcome outcome = bad(session, "set mid.baz.h = 1");
    CHECK(contains(outcome.message, "unresolved"));
    CHECK(contains(outcome.message, "'mid'"));
    CHECK(!session.dirty());
}

TEST(a_name_that_is_not_a_submodel_in_the_model_reached_is_an_error_naming_the_file) {
    TempDir dir("ultrasimple_setsub_notsub");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = bad(session, "set mid.nothing.x.y = 1");
    CHECK(contains(outcome.message, "mid.usm"));
    CHECK(contains(outcome.message, "nothing"));
    CHECK(!session.dirty());
}

TEST(a_target_in_the_current_model_still_works_as_before) {
    TempDir dir("ultrasimple_setsub_local");
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param w = 2");
    ok(session, "box top size=(1, 1, 1)");

    ok(session, "set w = 4");
    ok(session, "set top.width = w + 1");
    CHECK(contains(ok(session, "list").message, "w = 4  ->  4"));
    CHECK(contains(ok(session, "list").message, "size=(w + 1, 1, 1)"));
}
