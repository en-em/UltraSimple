#include <filesystem>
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

// baz.usm: h = 3. It evaluates for any h, so only a container can object.
void make_baz(const std::filesystem::path& dir) {
    Session baz{core::Document{}, dir / "baz.usm"};
    ok(baz, "param h = 3");
    ok(baz, "save");
}

// mid.usm: an instance of baz.
void make_mid(const std::filesystem::path& dir) {
    Session mid{core::Document{}, dir / "mid.usm"};
    ok(mid, "sub baz");
    ok(mid, "save");
}

// main.usm: an instance of mid and x = 10 / mid.baz.h, which fails if h is 0.
Session make_main(const std::filesystem::path& dir) {
    Session session{core::Document{}, dir / "main.usm"};
    ok(session, "sub mid");
    ok(session, "param x = 10 / mid.baz.h");
    ok(session, "save");
    return session;
}

}  // namespace

TEST(a_command_on_the_active_model_that_breaks_the_viewed_one_changes_nothing) {
    TempDir dir{"ultrasimple_guard_edit"};
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid.baz");
    const Outcome outcome = bad(session, "set h = 0");
    CHECK(contains(outcome.message, "main.usm"));
    CHECK(contains(outcome.message, "viewed"));
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "h = 3"));
}

TEST(the_same_command_with_a_value_the_viewed_model_accepts_works) {
    TempDir dir{"ultrasimple_guard_accepts"};
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid.baz");
    bad(session, "set h = 0");
    ok(session, "set h = 5");
    CHECK(session.dirty());
    ok(session, "edit");
    CHECK(contains(ok(session, "list").message, "x = 10 / mid.baz.h  ->  2"));
}

TEST(set_through_a_submodel_of_the_active_model_checks_the_viewed_model_too) {
    TempDir dir{"ultrasimple_guard_set"};
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid");
    const Outcome outcome = bad(session, "set baz.h = 0");
    CHECK(contains(outcome.message, "viewed"));
    CHECK(!session.dirty());

    ok(session, "edit mid.baz");
    CHECK(contains(ok(session, "list").message, "h = 3"));
}

// The history also holds the commands that built main.usm, so the test looks at
// what one undo does, not at whether the history is empty: it must take back
// the last accepted change (h = 5) and not a refused one.
TEST(a_refused_command_is_not_an_undo_step) {
    TempDir dir{"ultrasimple_guard_undo"};
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    ok(session, "edit mid.baz");
    ok(session, "set h = 5");
    bad(session, "set h = 0");
    CHECK(contains(ok(session, "list").message, "h = 5"));

    ok(session, "undo");
    CHECK(!session.dirty());
    CHECK(contains(ok(session, "list").message, "h = 3"));
}

TEST(a_command_on_the_viewed_model_is_checked_as_before) {
    TempDir dir{"ultrasimple_guard_viewed"};
    make_baz(dir.path);
    make_mid(dir.path);
    Session session = make_main(dir.path);

    bad(session, "set mid.baz.h = 0");
    CHECK(!session.dirty());
    ok(session, "set mid.baz.h = 5");
    CHECK(session.dirty());
}
