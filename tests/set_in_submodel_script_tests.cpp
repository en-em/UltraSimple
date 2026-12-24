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

// baz.usm (h = 3), mid.usm (an instance of baz) and main.usm (an instance of
// mid), all saved.
void make_models(const std::filesystem::path& dir) {
    {
        Session baz(core::Document(), dir / "baz.usm");
        ok(baz, "param h = 3");
        ok(baz, "save");
    }
    {
        Session mid(core::Document(), dir / "mid.usm");
        ok(mid, "sub baz");
        ok(mid, "param z = baz.h * 2");
        ok(mid, "save");
    }
    Session main(core::Document(), dir / "main.usm");
    ok(main, "sub mid");
    ok(main, "param x = mid.baz.h");
    ok(main, "save");
}

std::string baz_on_disk(const std::filesystem::path& dir) {
    Session baz = Session::open(dir / "baz.usm");
    return baz.execute_line("list").message;
}

}  // namespace

TEST(a_script_that_sets_inside_a_submodel_and_saves_writes_that_model) {
    TempDir dir("ultrasimple_setsub_script_save");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    std::istringstream script("set mid.baz.h = 10\nsave\n");
    std::ostringstream out;
    std::ostringstream err;
    const int status = app::run_script(session, script, "edit.txt", out, err);

    CHECK(status == app::kExitOk);
    CHECK(err.str().empty());
    CHECK(contains(out.str(), "baz.usm changed; used once in this model"));
    CHECK(!contains(out.str(), "unsaved changes"));
    CHECK(!session.dirty());
    CHECK(contains(baz_on_disk(dir.path), "h = 10"));
}

TEST(a_script_without_save_leaves_the_files_alone_and_says_so) {
    TempDir dir("ultrasimple_setsub_script_nosave");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    std::istringstream script("set mid.baz.h = 10\n");
    std::ostringstream out;
    std::ostringstream err;
    const int status = app::run_script(session, script, "edit.txt", out, err);

    CHECK(status == app::kExitOk);
    CHECK(contains(out.str(), "unsaved changes"));
    CHECK(session.dirty());
    CHECK(contains(baz_on_disk(dir.path), "h = 3"));
}

TEST(a_script_that_fails_inside_a_submodel_stops_and_saves_nothing) {
    TempDir dir("ultrasimple_setsub_script_fail");
    make_models(dir.path);
    Session session = Session::open(dir.path / "main.usm");

    std::istringstream script("set mid.baz.h = 10\nset mid.baz.nothing = 1\nsave\n");
    std::ostringstream out;
    std::ostringstream err;
    const int status = app::run_script(session, script, "edit.txt", out, err);

    CHECK(status == app::kExitScript);
    CHECK(contains(err.str(), "edit.txt:2: error:"));
    CHECK(contains(err.str(), "baz.usm"));
    CHECK(contains(err.str(), "changes made before the error were not saved"));
    CHECK(contains(baz_on_disk(dir.path), "h = 3"));
}
