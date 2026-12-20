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

// leg.usm: a parameter h = 3 and a box b of size (2, 3, 4).
void make_leg(const std::filesystem::path& dir) {
    Session leg(core::Document(), dir / "leg.usm");
    ok(leg, "param h = 3");
    ok(leg, "box b size=(2, 3, 4)");
    ok(leg, "save");
}

Session make_container(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "save");
    return session;
}

}  // namespace

TEST(a_parameter_of_a_submodel_can_be_read_and_is_shown_by_name) {
    TempDir dir("ultrasimple_nested_param");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "param x = leg.h * 2");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = leg.h * 2  ->  6"));
    CHECK(!contains(listing.message, "@"));
}

TEST(a_box_dimension_of_a_submodel_can_be_read) {
    TempDir dir("ultrasimple_nested_box");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "param w = leg.b.width");
    ok(session, "param d = leg.b.depth");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "w = leg.b.width  ->  2"));
    CHECK(contains(listing.message, "d = leg.b.depth  ->  4"));
}

TEST(a_box_can_be_sized_from_a_submodel) {
    TempDir dir("ultrasimple_nested_size");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "box top size=(leg.b.width, leg.h, 1)");
    CHECK(contains(ok(session, "list").message, "size=(leg.b.width, leg.h, 1)"));
}

TEST(reads_go_through_two_levels_and_a_child_can_read_its_own_child) {
    TempDir dir("ultrasimple_nested_levels");
    {
        Session inner(core::Document(), dir.path / "inner.usm");
        ok(inner, "param k = 5");
        ok(inner, "save");
    }
    {
        Session mid(core::Document(), dir.path / "mid.usm");
        ok(mid, "sub inner");
        ok(mid, "param y = inner.k * 2");
        ok(mid, "save");
    }
    Session session = make_container(dir.path);
    ok(session, "sub mid");
    ok(session, "param x = mid.inner.k + 1");
    ok(session, "param z = mid.y");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "x = mid.inner.k + 1  ->  6"));
    CHECK(contains(listing.message, "z = mid.y  ->  10"));
}

TEST(the_same_file_included_twice_is_read_independently) {
    TempDir dir("ultrasimple_nested_twice");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub a leg.usm");
    ok(session, "sub b leg.usm");
    ok(session, "param s = a.h + b.h");
    CHECK(contains(ok(session, "list").message, "s = a.h + b.h  ->  6"));
}

TEST(renaming_a_submodel_follows_in_expressions) {
    TempDir dir("ultrasimple_nested_rename");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "param x = leg.h");
    ok(session, "rename leg foot");
    CHECK(contains(ok(session, "list").message, "x = foot.h  ->  3"));
}

TEST(expressions_into_a_submodel_survive_saving_and_opening) {
    TempDir dir("ultrasimple_nested_reopen");
    make_leg(dir.path);
    {
        Session session = make_container(dir.path);
        ok(session, "sub leg");
        ok(session, "param x = leg.h * 2");
        ok(session, "save");
    }
    Session loaded = Session::open(dir.path / "main.usm");
    CHECK(loaded.load_warnings().empty());
    CHECK(contains(ok(loaded, "list").message, "x = leg.h * 2  ->  6"));
}

TEST(undo_removes_an_expression_into_a_submodel) {
    TempDir dir("ultrasimple_nested_undo");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "param x = leg.h");
    ok(session, "undo");
    CHECK(session.document().parameter_count() == 0);
}

// ---- errors name things; ids are never shown ----

TEST(an_unknown_name_in_a_submodel_is_reported_by_name) {
    TempDir dir("ultrasimple_nested_unknown");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    const Outcome outcome = bad(session, "param x = leg.nothing");
    CHECK(contains(outcome.message, "unknown name 'nothing'"));
    CHECK(contains(outcome.message, "leg"));
    CHECK(!contains(outcome.message, "@"));
    CHECK(session.document().parameter_count() == 0);
    CHECK(!session.can_undo() || session.document().parameter_count() == 0);
}

TEST(a_field_a_box_does_not_have_is_reported_with_the_file) {
    TempDir dir("ultrasimple_nested_field");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    const Outcome outcome = bad(session, "param x = leg.b.radius");
    CHECK(contains(outcome.message, "no field 'radius'"));
    CHECK(contains(outcome.message, "leg.usm"));
    CHECK(!contains(outcome.message, "@"));
}

TEST(a_submodel_alone_is_not_a_value) {
    TempDir dir("ultrasimple_nested_alone");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    const Outcome outcome = bad(session, "param x = leg + 1");
    CHECK(contains(outcome.message, "'leg' is not a scalar parameter"));
    CHECK(!contains(outcome.message, "@"));
}

TEST(a_parameter_has_no_fields_even_in_a_submodel) {
    TempDir dir("ultrasimple_nested_nofields");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    const Outcome outcome = bad(session, "param x = leg.h.extra");
    CHECK(contains(outcome.message, "'h' has no fields"));
    CHECK(!contains(outcome.message, "@"));
}

TEST(an_expression_into_a_missing_submodel_file_is_refused_by_name) {
    TempDir dir("ultrasimple_nested_missing");
    make_leg(dir.path);
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    std::error_code error;
    std::filesystem::remove(dir.path / "leg.usm", error);
    const Outcome outcome = bad(session, "param x = leg.h");
    CHECK(contains(outcome.message, "unresolved"));
    CHECK(contains(outcome.message, "'leg'"));
    CHECK(!contains(outcome.message, "@"));
}

TEST(a_model_without_a_file_cannot_read_from_a_submodel) {
    Session session(core::Document(), std::filesystem::path());
    const Outcome outcome = bad(session, "param x = leg.h");
    CHECK(!contains(outcome.message, "@"));
}
