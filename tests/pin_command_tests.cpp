#include <filesystem>
#include <sstream>
#include <string>
#include <system_error>

#include "app/shell.hpp"
#include "cmd/session.hpp"
#include "core/control.hpp"
#include "core/document.hpp"
#include "core/uuid.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;
using core::ControlWidget;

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

std::size_t count_of(const std::string& text, const std::string& part) {
    std::size_t count = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1)) {
        ++count;
    }
    return count;
}

Session memory_session() { return Session{core::Document{}, std::filesystem::path{}}; }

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

}  // namespace

TEST(pin_adds_a_control_with_the_default_options) {
    Session session = memory_session();
    ok(session, "param w = 2");
    const Outcome outcome = ok(session, "pin w");
    CHECK(contains(outcome.message, "Pinned w"));
    CHECK(session.document().controls().size() == 1);
    const core::Control& control = session.document().controls()[0];
    CHECK(control.widget == ControlWidget::Both);
    CHECK(!control.min.has_value());
    CHECK(!control.max.has_value());
    CHECK(!control.step.has_value());
    CHECK(session.dirty());
}

TEST(pin_stores_every_option) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "pin w min=0 max=10 step=0.5 slider");
    const core::Control& control = session.document().controls()[0];
    CHECK(control.widget == ControlWidget::Slider);
    CHECK(control.min.value() == 0.0);
    CHECK(control.max.value() == 10.0);
    CHECK(control.step.value() == 0.5);
}

TEST(pin_works_on_a_parameter_that_is_an_expression) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = w * 3");
    ok(session, "pin h field");
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == ControlWidget::Field);
}

TEST(pinning_again_replaces_every_option_and_keeps_the_place) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = 3");
    ok(session, "pin w min=0 max=10 slider");
    ok(session, "pin h");
    const Outcome outcome = ok(session, "pin w field");
    CHECK(contains(outcome.message, "Changed the pin of w"));

    CHECK(session.document().controls().size() == 2);
    const core::Control& first = session.document().controls()[0];
    CHECK(first.widget == ControlWidget::Field);
    CHECK(!first.min.has_value());
    CHECK(!first.max.has_value());
}

TEST(pin_of_an_unknown_name_or_a_shape_changes_nothing) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "box b");

    const Outcome unknown = session.execute_line("pin nothing");
    CHECK(!unknown.ok);
    CHECK(contains(unknown.message, "nothing"));

    const Outcome shape = session.execute_line("pin b");
    CHECK(!shape.ok);
    CHECK(contains(shape.message, "not a parameter"));
    CHECK(contains(shape.message, "shape"));

    CHECK(session.document().controls().empty());
}

TEST(a_refused_pin_leaves_the_existing_pin_as_it_was) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "pin w slider");
    const Outcome refused = session.execute_line("pin w min=5 max=1");
    CHECK(!refused.ok);
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == ControlWidget::Slider);
}

TEST(unpin_removes_the_control) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "pin w");
    const Outcome outcome = ok(session, "unpin w");
    CHECK(contains(outcome.message, "Unpinned w"));
    CHECK(session.document().controls().empty());
}

TEST(unpin_of_a_parameter_that_is_not_pinned_says_so) {
    Session session = memory_session();
    ok(session, "param w = 2");
    const Outcome outcome = session.execute_line("unpin w");
    CHECK(!outcome.ok);
    CHECK(contains(outcome.message, "'w' is not pinned"));

    const Outcome unknown = session.execute_line("unpin nothing");
    CHECK(!unknown.ok);
}

TEST(undo_and_redo_cover_pin_and_unpin) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "pin w slider");
    CHECK(session.document().controls().size() == 1);

    ok(session, "undo");
    CHECK(session.document().controls().empty());
    ok(session, "redo");
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == ControlWidget::Slider);

    ok(session, "unpin w");
    CHECK(session.document().controls().empty());
    ok(session, "undo");
    CHECK(session.document().controls().size() == 1);
}

TEST(pins_survive_save_and_reopen) {
    TempDir dir{"ultrasimple_pin_save"};
    {
        Session session{core::Document{}, dir.path / "m.usm"};
        ok(session, "param w = 2");
        ok(session, "pin w min=1 max=3 step=0.5 slider");
        ok(session, "save");
    }
    Session reopened = Session::open(dir.path / "m.usm");
    CHECK(reopened.load_warnings().empty());
    CHECK(reopened.document().controls().size() == 1);
    const core::Control& control = reopened.document().controls()[0];
    CHECK(control.widget == ControlWidget::Slider);
    CHECK(control.min.value() == 1.0);
    CHECK(control.max.value() == 3.0);
    CHECK(control.step.value() == 0.5);
}

TEST(a_pin_follows_a_rename_of_its_parameter) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "pin w");
    ok(session, "rename w width");
    CHECK(session.document().controls().size() == 1);
    CHECK(io::snapshot(session.document()).controls[0].name == "width");
    ok(session, "unpin width");
    CHECK(session.document().controls().empty());
}

TEST(deleting_a_pinned_parameter_removes_its_pin) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = 3");
    ok(session, "pin w");
    ok(session, "pin h");
    const Outcome outcome = ok(session, "delete w");
    CHECK(contains(outcome.message, "removed the pin of w"));
    CHECK(session.document().controls().size() == 1);
    ok(session, "undo");
    CHECK(session.document().controls().size() == 2);
}

TEST(deleting_a_parameter_that_is_not_pinned_says_nothing_about_pins) {
    Session session = memory_session();
    ok(session, "param w = 2");
    const Outcome outcome = ok(session, "delete w");
    CHECK(!contains(outcome.message, "pin"));
}

TEST(the_question_before_a_delete_lists_the_pins_of_the_dependents) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = w * 3");
    ok(session, "pin w");
    ok(session, "pin h");

    const Outcome question = session.execute_line("delete w");
    CHECK(!question.ok);
    CHECK(question.confirmation_needed);
    CHECK(contains(question.message, "the pin of h"));
    CHECK(!contains(question.message, "the pin of w"));
    CHECK(session.document().controls().size() == 2);

    const Outcome done = ok(session, "delete w force");
    CHECK(contains(done.message, "removed the pin of w, h"));
    CHECK(session.document().controls().empty());
}

TEST(list_marks_pinned_parameters_with_their_options) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = 3");
    ok(session, "pin w min=0 max=10 slider");

    const Outcome outcome = ok(session, "list");
    CHECK(contains(outcome.message, "[pinned: slider, min=0, max=10]"));
    CHECK(count_of(outcome.message, "[pinned") == 1);
}

TEST(list_reports_a_pin_whose_parameter_is_missing) {
    core::Document document;
    core::Control control;
    control.parameter = core::Uuid::generate();
    control.name = "gone";
    control.widget = ControlWidget::Field;
    document.set_control(control);
    Session session{std::move(document), std::filesystem::path{}};

    const Outcome outcome = ok(session, "list");
    CHECK(contains(outcome.message, "pin of missing parameter 'gone'"));
    CHECK(contains(outcome.message, "field"));
}

TEST(help_lists_pin_and_unpin) {
    Session session = memory_session();
    const Outcome outcome = ok(session, "help");
    CHECK(contains(outcome.message, "pin name"));
    CHECK(contains(outcome.message, "unpin name"));
}

TEST(pin_acts_on_the_active_model_not_the_viewed_one) {
    TempDir dir{"ultrasimple_pin_active"};
    {
        Session baz{core::Document{}, dir.path / "baz.usm"};
        ok(baz, "param h = 3");
        ok(baz, "save");
    }
    {
        Session main{core::Document{}, dir.path / "main.usm"};
        ok(main, "sub baz");
        ok(main, "save");
    }
    Session session = Session::open(dir.path / "main.usm");
    ok(session, "edit baz");
    ok(session, "pin h slider");
    CHECK(session.active_document().controls().size() == 1);
    CHECK(session.document().controls().empty());

    ok(session, "edit");
    const Outcome outcome = session.execute_line("pin h");
    CHECK(!outcome.ok);
}

TEST(a_script_stops_at_the_first_bad_pin) {
    Session session = memory_session();
    ok(session, "param w = 2");
    ok(session, "param h = 3");

    std::istringstream script("pin w slider\npin nothing\npin h\n");
    std::ostringstream out;
    std::ostringstream err;
    const int status = app::run_script(session, script, "pins.txt", out, err);
    CHECK(status != 0);
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == ControlWidget::Slider);
}

TEST(a_script_can_pin_and_unpin) {
    Session session = memory_session();
    ok(session, "param w = 2");

    std::istringstream script("pin w max=4\n// a comment\nunpin w\npin w field\n");
    std::ostringstream out;
    std::ostringstream err;
    const int status = app::run_script(session, script, "pins.txt", out, err);
    CHECK(status == 0);
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == ControlWidget::Field);
    CHECK(!session.document().controls()[0].max.has_value());
}
