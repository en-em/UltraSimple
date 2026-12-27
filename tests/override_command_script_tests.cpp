#include <filesystem>
#include <sstream>
#include <string>
#include <system_error>

#include "app/cli.hpp"
#include "app/shell.hpp"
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

// leg.usm (h = 3 and a box foot) and main.usm (an instance of leg and x = leg.h),
// both saved.
void make_models(const std::filesystem::path& dir) {
    {
        Session leg(core::Document(), dir / "leg.usm");
        ok(leg, "param h = 3");
        ok(leg, "box foot size=(1, 2, 3)");
        ok(leg, "save");
    }
    Session main(core::Document(), dir / "main.usm");
    ok(main, "sub leg");
    ok(main, "param x = leg.h");
    ok(main, "save");
}

// What `list` says about a model as it is on disk.
std::string on_disk(const std::filesystem::path& file) {
    Session session = Session::open(file);
    return session.execute_line("list").message;
}

struct ScriptResult {
    int status{0};
    std::string out;
    std::string err;
};

ScriptResult run(Session& session, const std::string& text) {
    std::istringstream script(text);
    std::ostringstream out;
    std::ostringstream err;
    ScriptResult result;
    result.status = app::run_script(session, script, "edit.txt", out, err);
    result.out = out.str();
    result.err = err.str();
    return result;
}

}  // namespace

TEST(a_script_with_set_bang_and_hide_and_save_writes_the_container_only) {
    TempDir dir("ultrasimple_override_script_save");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    const ScriptResult result = run(session, "set! leg.h = 10\nhide leg.foot\nsave\n");

    CHECK(result.status == app::kExitOk);
    CHECK(result.err.empty());
    CHECK(contains(result.out, "Overrode leg.h"));
    CHECK(contains(result.out, "Hid leg.foot"));
    CHECK(!contains(result.out, "unsaved changes"));
    CHECK(!session.dirty());

    const std::string container = on_disk(dir.path / "main.usm");
    CHECK(contains(container, "x = leg.h  ->  10"));
    CHECK(contains(container, "h = 10  (leg.usm: 3)"));
    CHECK(contains(container, "hidden: foot"));
    CHECK(contains(on_disk(dir.path / "leg.usm"), "h = 3"));
}

TEST(a_script_without_save_writes_no_override_and_says_so) {
    TempDir dir("ultrasimple_override_script_nosave");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    const ScriptResult result = run(session, "set! leg.h = 10\nhide leg.foot\n");

    CHECK(result.status == app::kExitOk);
    CHECK(contains(result.out, "unsaved changes"));
    CHECK(session.dirty());
    const std::string container = on_disk(dir.path / "main.usm");
    CHECK(contains(container, "x = leg.h  ->  3"));
    CHECK(!contains(container, "(leg.usm: 3)"));
    CHECK(!contains(container, "hidden:"));
}

TEST(a_script_that_fails_on_an_override_stops_and_saves_nothing) {
    TempDir dir("ultrasimple_override_script_fail");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    const ScriptResult result =
        run(session, "set! leg.h = 10\nset! leg.nothing = 1\nsave\n");

    CHECK(result.status == app::kExitScript);
    CHECK(contains(result.err, "edit.txt:2: error:"));
    CHECK(contains(result.err, "nothing"));
    CHECK(contains(result.err, "changes made before the error were not saved"));
    CHECK(!contains(on_disk(dir.path / "main.usm"), "(leg.usm: 3)"));
}

TEST(a_script_can_remove_an_override_and_show_a_hidden_shape) {
    TempDir dir("ultrasimple_override_script_unset");
    make_models(dir.path);
    {
        Session session = Session::open(dir.path / "main.usm");
        ok(session, "set! leg.h = 10");
        ok(session, "hide leg.foot");
        ok(session, "save");
    }
    Session session = Session::open(dir.path / "main.usm");

    const ScriptResult result = run(session, "unset! leg.h\nshow leg.foot\nsave\n");

    CHECK(result.status == app::kExitOk);
    CHECK(result.err.empty());
    const std::string container = on_disk(dir.path / "main.usm");
    CHECK(contains(container, "x = leg.h  ->  3"));
    CHECK(!contains(container, "(leg.usm: 3)"));
    CHECK(!contains(container, "hidden:"));
}

TEST(a_script_reports_the_line_of_a_command_that_is_refused) {
    TempDir dir("ultrasimple_override_script_refused");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    const ScriptResult result = run(session, "show leg.foot\n");
    CHECK(result.status == app::kExitScript);
    CHECK(contains(result.err, "edit.txt:1: error:"));
    CHECK(contains(result.err, "not hidden"));

    const ScriptResult parse = run(session, "set! height = 1\n");
    CHECK(parse.status == app::kExitScript);
    CHECK(contains(parse.err, "edit.txt:1: error:"));
}

TEST(a_script_overrides_a_grandchild_and_the_outermost_override_wins) {
    TempDir dir("ultrasimple_override_script_three_levels");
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
    {
        Session top(core::Document(), dir.path / "top.usm");
        ok(top, "sub mid");
        ok(top, "param z = mid.y");
        ok(top, "save");
    }
    Session session = Session::open(dir.path / "top.usm");
    CHECK(contains(session.execute_line("list").message, "z = mid.y  ->  9"));

    const ScriptResult result =
        run(session, "set! mid.inner.k = 7\nset! mid.inner.b.width = 5\nhide mid.inner.b\nsave\n");

    CHECK(result.status == app::kExitOk);
    CHECK(result.err.empty());
    const std::string top = on_disk(dir.path / "top.usm");
    CHECK(contains(top, "z = mid.y  ->  7"));
    CHECK(contains(top, "inner.k = 7  (inner.usm: 3)"));
    CHECK(contains(top, "inner.b.width = 5  (inner.usm: 1)"));
    CHECK(contains(top, "hidden: inner.b"));
    CHECK(contains(on_disk(dir.path / "mid.usm"), "k = 9  (inner.usm: 3)"));
}
