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

// leg.usm: h = 3, k = h * 2 and a box foot of size (1, 2, 3).
void make_leg(const std::filesystem::path& dir) {
    Session leg(core::Document(), dir / "leg.usm");
    ok(leg, "param h = 3");
    ok(leg, "param k = h * 2");
    ok(leg, "box foot size=(1, 2, 3)");
    ok(leg, "save");
}

// main.usm: an instance of leg and x = leg.h. Saved, so nothing is unsaved.
Session make_main(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "sub leg");
    ok(session, "param x = leg.h");
    ok(session, "save");
    return session;
}

std::size_t count_of(const std::string& text, const std::string& part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) {
        ++count;
    }
    return count;
}

}  // namespace

TEST(set_bang_overrides_a_parameter_and_leaves_the_childs_file_alone) {
    TempDir dir("ultrasimple_override_param");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    const Outcome outcome = ok(session, "set! leg.h = 10");
    CHECK(contains(outcome.message, "leg.h"));
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  10"));
    CHECK(contains(listing.message, "h = 10  (leg.usm: 3)"));

    Session on_disk = Session::open(dir.path / "leg.usm");
    CHECK(contains(ok(on_disk, "list").message, "h = 3  ->  3"));
}

TEST(set_bang_overrides_a_dimension_of_a_shape) {
    TempDir dir("ultrasimple_override_dimension");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param w = leg.foot.width");

    ok(session, "set! leg.foot.width = 5");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "w = leg.foot.width  ->  5"));
    CHECK(contains(listing.message, "foot.width = 5  (leg.usm: 1)"));
}

TEST(the_value_of_set_bang_is_read_in_this_model) {
    TempDir dir("ultrasimple_override_scope");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param t = 4");

    ok(session, "set! leg.h = t / 2");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  2"));
    CHECK(contains(listing.message, "h = t / 2  (leg.usm: 3)"));
}

TEST(setting_an_override_again_replaces_it) {
    TempDir dir("ultrasimple_override_replace");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    ok(session, "set! leg.h = 10");
    const Outcome second = ok(session, "set! leg.h = 20");
    CHECK(contains(second.message, "Replaced"));
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  20"));
    CHECK(count_of(listing.message, "(leg.usm: 3)") == 1);
}

TEST(unset_bang_removes_the_override_and_fails_when_there_is_none) {
    TempDir dir("ultrasimple_override_unset");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    bad(session, "unset! leg.h");

    ok(session, "set! leg.h = 10");
    ok(session, "unset! leg.h");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  3"));
    CHECK(!contains(listing.message, "(leg.usm: 3)"));

    const Outcome again = bad(session, "unset! leg.h");
    CHECK(contains(again.message, "no override"));
}

TEST(hide_and_show_a_shape_of_a_child) {
    TempDir dir("ultrasimple_override_hide");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    ok(session, "hide leg.foot");
    CHECK(contains(ok(session, "list").message, "hidden: foot"));
    CHECK(contains(bad(session, "hide leg.foot").message, "already hidden"));

    ok(session, "show leg.foot");
    CHECK(!contains(ok(session, "list").message, "hidden:"));
    CHECK(contains(bad(session, "show leg.foot").message, "not hidden"));
}

TEST(hiding_something_that_is_not_a_shape_is_an_error) {
    TempDir dir("ultrasimple_override_hide_errors");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    CHECK(contains(bad(session, "hide leg.h").message, "not a shape"));
    bad(session, "hide leg.foot.width");
    bad(session, "hide leg");
    bad(session, "hide leg.nothing");
    CHECK(!session.dirty());
}

TEST(set_bang_errors_name_the_problem_and_change_nothing) {
    TempDir dir("ultrasimple_override_errors");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param t = 4");
    ok(session, "save");
    CHECK(!session.dirty());

    const Outcome unknown_child_name = bad(session, "set! leg.nothing = 1");
    CHECK(contains(unknown_child_name.message, "nothing"));
    CHECK(contains(unknown_child_name.message, "leg.usm"));

    CHECK(contains(bad(session, "set! nothing.h = 1").message, "nothing"));

    const Outcome not_a_submodel = bad(session, "set! t.h = 1");
    CHECK(contains(not_a_submodel.message, "not a submodel"));
    CHECK(contains(not_a_submodel.message, "set t.h"));

    const Outcome wrong_field = bad(session, "set! leg.foot.radius = 1");
    CHECK(contains(wrong_field.message, "no field 'radius'"));
    CHECK(contains(wrong_field.message, "width, height, depth"));

    CHECK(contains(bad(session, "set! leg.foot = 1").message, "shape"));
    CHECK(contains(bad(session, "set! leg.k = 1").message, "plain number"));
    CHECK(contains(bad(session, "set! leg.h = nothing").message, "nothing"));
    CHECK(contains(bad(session, "set! leg = 1").message, "set leg"));
    bad(session, "set! leg.h = (1, 2, 3)");

    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  3"));
}

TEST(a_path_through_an_unresolved_submodel_is_an_error) {
    TempDir dir("ultrasimple_override_unresolved");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    std::error_code error;
    std::filesystem::remove(dir.path / "leg.usm", error);

    CHECK(contains(bad(session, "set! leg.h = 1").message, "unresolved"));
    CHECK(contains(bad(session, "hide leg.foot").message, "unresolved"));
    CHECK(!session.dirty());
}

TEST(an_override_that_would_make_the_model_cyclic_changes_nothing) {
    TempDir dir("ultrasimple_override_cycle");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    bad(session, "set! leg.h = x");
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  3"));
}

TEST(undo_and_redo_cover_all_four_commands) {
    TempDir dir("ultrasimple_override_undo");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    ok(session, "set! leg.h = 10");
    ok(session, "undo");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  3"));
    ok(session, "redo");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  10"));

    ok(session, "unset! leg.h");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  3"));
    ok(session, "undo");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  10"));

    ok(session, "hide leg.foot");
    CHECK(contains(ok(session, "list").message, "hidden: foot"));
    ok(session, "undo");
    CHECK(!contains(ok(session, "list").message, "hidden:"));
    ok(session, "redo");
    CHECK(contains(ok(session, "list").message, "hidden: foot"));

    ok(session, "show leg.foot");
    CHECK(!contains(ok(session, "list").message, "hidden:"));
    ok(session, "undo");
    CHECK(contains(ok(session, "list").message, "hidden: foot"));
}

TEST(renaming_the_submodel_or_a_container_parameter_keeps_the_override_working) {
    TempDir dir("ultrasimple_override_rename");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param t = 4");
    ok(session, "set! leg.h = t");
    ok(session, "hide leg.foot");

    ok(session, "rename t tt");
    CHECK(contains(ok(session, "list").message, "h = tt  (leg.usm: 3)"));

    ok(session, "rename leg stem");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = stem.h  ->  4"));
    CHECK(contains(listing.message, "hidden: foot"));
}

TEST(deleting_a_parameter_that_an_override_uses_asks_and_then_removes_only_the_override) {
    TempDir dir("ultrasimple_override_delete");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param t = 4");
    ok(session, "set! leg.h = t");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  4"));

    const Outcome asked = session.execute_line("delete t");
    CHECK(!asked.ok);
    CHECK(asked.confirmation_needed);
    CHECK(contains(asked.message, "leg.h"));
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  4"));

    ok(session, "delete t force");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  3"));
    CHECK(!contains(listing.message, "(leg.usm: 3)"));
    CHECK(contains(listing.message, "leg (submodel)"));

    ok(session, "undo");
    CHECK(contains(ok(session, "list").message, "x = leg.h  ->  4"));
}

TEST(deleting_the_submodel_deletes_its_overrides_and_hides) {
    TempDir dir("ultrasimple_override_delete_submodel");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param y = 2");
    ok(session, "set! leg.h = y");
    ok(session, "hide leg.foot");

    ok(session, "delete leg force");
    const Outcome listing = ok(session, "list");
    CHECK(!contains(listing.message, "hidden:"));
    CHECK(!contains(listing.message, "(leg.usm: 3)"));
}

TEST(overrides_and_hides_survive_save_and_reopen) {
    TempDir dir("ultrasimple_override_reopen");
    make_leg(dir.path);
    {
        Session session = make_main(dir.path);
        ok(session, "set! leg.h = 10");
        ok(session, "set! leg.foot.depth = 7");
        ok(session, "hide leg.foot");
        ok(session, "save");
    }
    Session reopened = Session::open(dir.path / "main.usm");
    CHECK(reopened.load_warnings().empty());
    const Outcome listing = ok(reopened, "list");
    CHECK(contains(listing.message, "x = leg.h  ->  10"));
    CHECK(contains(listing.message, "foot.depth = 7  (leg.usm: 3)"));
    CHECK(contains(listing.message, "hidden: foot"));
}

TEST(overrides_reach_a_grandchild_and_the_outermost_one_wins) {
    TempDir dir("ultrasimple_override_three_levels");
    {
        Session inner(core::Document(), dir.path / "inner.usm");
        ok(inner, "param k = 3");
        ok(inner, "box b size=(1, 2, 3)");
        ok(inner, "save");
    }
    {
        Session mid(core::Document(), dir.path / "mid.usm");
        ok(mid, "sub inner");
        ok(mid, "set! inner.k = 9");
        ok(mid, "param y = inner.k");
        ok(mid, "save");
    }
    Session top(core::Document(), dir.path / "top.usm");
    ok(top, "sub mid");
    ok(top, "param z = mid.y");
    CHECK(contains(ok(top, "list").message, "z = mid.y  ->  9"));

    ok(top, "set! mid.inner.k = 7");
    const Outcome listing = ok(top, "list");
    CHECK(contains(listing.message, "z = mid.y  ->  7"));
    CHECK(contains(listing.message, "inner.k = 7  (inner.usm: 3)"));

    ok(top, "param w = mid.inner.b.width");
    ok(top, "set! mid.inner.b.width = 5");
    CHECK(contains(ok(top, "list").message, "w = mid.inner.b.width  ->  5"));

    ok(top, "hide mid.inner.b");
    CHECK(contains(ok(top, "list").message, "hidden: inner.b"));
    ok(top, "show mid.inner.b");
    CHECK(!contains(ok(top, "list").message, "hidden:"));
}

TEST(an_override_made_stale_by_an_edit_in_the_child_is_marked_and_can_be_removed) {
    TempDir dir("ultrasimple_override_stale");
    make_leg(dir.path);
    {
        Session session = make_main(dir.path);
        ok(session, "set! leg.h = 10");
        ok(session, "save");
    }
    {
        Session leg = Session::open(dir.path / "leg.usm");
        ok(leg, "param w = 2");
        ok(leg, "set h = w");
        ok(leg, "save");
    }

    Session session = Session::open(dir.path / "main.usm");
    bool warned = false;
    for (const std::string& warning : session.load_warnings()) {
        if (contains(warning, "stale")) {
            warned = true;
        }
    }
    CHECK(warned);
    CHECK(contains(ok(session, "list").message, "[stale:"));

    ok(session, "unset! leg.h");
    CHECK(!contains(ok(session, "list").message, "[stale:"));
}

TEST(an_override_of_a_deleted_parameter_can_still_be_removed_by_its_name) {
    TempDir dir("ultrasimple_override_deleted_target");
    make_leg(dir.path);
    {
        Session session(core::Document(), dir.path / "main.usm");
        ok(session, "sub leg");
        ok(session, "set! leg.h = 10");
        ok(session, "save");
    }
    {
        Session leg = Session::open(dir.path / "leg.usm");
        ok(leg, "delete h force");
        ok(leg, "save");
    }

    Session session = Session::open(dir.path / "main.usm");
    CHECK(contains(ok(session, "list").message, "[stale:"));
    const Outcome removed = ok(session, "unset! leg.h");
    CHECK(contains(removed.message, "leg.h"));
    CHECK(!contains(ok(session, "list").message, "[stale:"));
}

TEST(set_suggests_set_bang_when_the_value_only_fits_this_model) {
    TempDir dir("ultrasimple_override_set_hint");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "param top = 7");
    ok(session, "save");

    const Outcome outcome = bad(session, "set leg.h = top");
    CHECK(contains(outcome.message, "leg.usm"));
    CHECK(contains(outcome.message, "set! leg.h = top"));
    CHECK(!session.dirty());

    const Outcome unknown_everywhere = bad(session, "set leg.h = nowhere");
    CHECK(!contains(unknown_everywhere.message, "set! leg.h"));
}

TEST(help_lists_the_four_commands) {
    // Braces: with parentheses both arguments would read as function types.
    Session session{core::Document(), std::filesystem::path()};
    const Outcome help = ok(session, "help");
    CHECK(contains(help.message, "set! "));
    CHECK(contains(help.message, "unset! "));
    CHECK(contains(help.message, "hide "));
    CHECK(contains(help.message, "show "));
}
