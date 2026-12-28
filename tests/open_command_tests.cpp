#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <variant>

#include "app/cli.hpp"
#include "app/edit_shell.hpp"
#include "app/shell.hpp"
#include "cmd/command_parser.hpp"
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

// baz.usm: h = 3. mid.usm: an instance of baz. main.usm: an instance of mid.
// other.usm: a model that main.usm does not use. Returns main.usm as a session.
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
        Session other{core::Document{}, dir / "other.usm"};
        ok(other, "param z = 1");
        ok(other, "save");
    }
    {
        Session main{core::Document{}, dir / "main.usm"};
        ok(main, "sub mid");
        ok(main, "save");
    }
    return Session::open(dir / "main.usm");
}

std::string what_of(const std::string& line) {
    const cmd::ParseOutcome parsed = cmd::parse_line(line);
    CHECK(parsed.ok());
    CHECK(parsed.command.has_value());
    if (!parsed.command.has_value()) {
        return {};
    }
    const cmd::OpenCommand* open = std::get_if<cmd::OpenCommand>(&*parsed.command);
    CHECK(open != nullptr);
    return open != nullptr ? open->what : std::string();
}

}  // namespace

TEST(open_parses_a_name_a_chain_and_a_path) {
    CHECK(what_of("open leg") == "leg");
    CHECK(what_of("open mid.baz") == "mid.baz");
    CHECK(what_of("open other.usm") == "other.usm");
    CHECK(what_of("  open   parts/oak.usm  ") == "parts/oak.usm");
}

TEST(open_takes_a_quoted_path_with_spaces) {
    CHECK(what_of("open \"parts/oak leg.usm\"") == "parts/oak leg.usm");
}

TEST(open_needs_exactly_one_argument) {
    CHECK(!cmd::parse_line("open").ok());
    CHECK(!cmd::parse_line("open a b").ok());
    CHECK(!cmd::parse_line("open \"unterminated").ok());
    CHECK(!cmd::parse_line("open \"\"").ok());
}

TEST(open_reports_the_request_and_changes_nothing) {
    TempDir dir{"ultrasimple_open_request"};
    Session main = make_main(dir.path);

    const Outcome outcome = ok(main, "open mid.baz");
    CHECK(outcome.open_window == "mid.baz");
    CHECK(contains(outcome.message, "baz.usm"));
    CHECK(!main.dirty());
    CHECK(!main.can_undo());
    CHECK(main.is_viewing_active());

    Session window = main.new_window(outcome.open_window);
    CHECK(window.file().filename() == "baz.usm");
}

TEST(open_takes_a_path_when_no_submodel_is_meant) {
    TempDir dir{"ultrasimple_open_path"};
    Session main = make_main(dir.path);

    const Outcome outcome = ok(main, "open other.usm");
    CHECK(outcome.open_window == "other.usm");
    CHECK(contains(outcome.message, "other.usm"));
}

TEST(open_prefers_a_submodel_name_to_a_file) {
    TempDir dir{"ultrasimple_open_name_first"};
    Session main = make_main(dir.path);
    {
        std::ofstream decoy{dir.path / "mid"};
        decoy << "not a model";
    }

    const Outcome outcome = ok(main, "open mid");
    CHECK(contains(outcome.message, "mid.usm"));
}

TEST(open_refuses_what_is_neither_a_submodel_nor_a_file) {
    TempDir dir{"ultrasimple_open_refused"};
    Session main = make_main(dir.path);

    for (const char* line : {"open nothing", "open mid.nothing", "open missing.usm"}) {
        const Outcome outcome = main.execute_line(line);
        CHECK(!outcome.ok);
        CHECK(outcome.open_window.empty());
    }
}

TEST(the_edit_shell_passes_the_request_on_and_reports_no_change) {
    TempDir dir{"ultrasimple_open_shell"};
    Session main = make_main(dir.path);
    app::EditShell shell{main};

    const app::EditShell::Result result = shell.submit("open mid.baz");
    CHECK(result.open_window == "mid.baz");
    CHECK(!result.changed);
    CHECK(!result.quit);

    const app::EditShell::Result refused = shell.submit("open nothing");
    CHECK(refused.open_window.empty());
    CHECK(refused.lines.size() == 1);
    CHECK(refused.lines.front().kind == app::EditShell::Kind::Error);
}

TEST(the_terminal_edit_loop_says_that_open_needs_a_window) {
    TempDir dir{"ultrasimple_open_terminal"};
    Session main = make_main(dir.path);

    std::istringstream in{"open mid.baz\nquit\n"};
    std::ostringstream out;
    std::ostringstream err;
    CHECK(app::run_edit(main, in, out, err) == app::kExitOk);
    CHECK(contains(err.str(), "graphical window"));
    CHECK(!contains(out.str(), "Opening"));
}

TEST(a_script_cannot_open_a_window) {
    TempDir dir{"ultrasimple_open_script"};
    Session main = make_main(dir.path);

    std::istringstream script{"open mid.baz\n"};
    std::ostringstream out;
    std::ostringstream err;
    CHECK(app::run_script(main, script, "t.us", out, err) == app::kExitScript);
    CHECK(contains(err.str(), "t.us:1"));
    CHECK(contains(err.str(), "graphical window"));
}
