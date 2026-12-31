#include <cstdint>
#include <filesystem>
#include <string>

#include "cmd/session.hpp"
#include "core/control.hpp"
#include "core/document.hpp"
#include "test_framework.hpp"
#include "cmd/command_parser.hpp"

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

Outcome ok_in(Session& session, const std::string& line, std::uint64_t gesture) {
    Outcome outcome = session.execute_line(line, gesture);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
    return outcome;
}

Session memory_session() { return Session{core::Document{}, std::filesystem::path{}}; }

// The text of the parameter `name`, or "-" if there is none.
std::string source_of(const Session& session, const std::string& name) {
    const std::optional<core::Uuid> id = session.document().resolve(name);
    if (!id.has_value() || session.document().parameter(*id) == nullptr) {
        return "-";
    }
    return session.document().parameter(*id)->source();
}

}  // namespace

TEST(a_whole_gesture_is_one_undo_step) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    ok_in(session, "set w = 3", gesture);
    ok_in(session, "set w = 4", gesture);
    CHECK(source_of(session, "w") == "4");

    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "-");
    CHECK(!session.can_undo());
}

TEST(redo_puts_back_the_end_of_the_gesture) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    ok_in(session, "set w = 3", gesture);

    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
    ok(session, "redo");
    CHECK(source_of(session, "w") == "3");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}

TEST(two_gestures_are_two_undo_steps) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t first = session.begin_gesture();
    const std::uint64_t second = session.begin_gesture();
    CHECK(first != second);
    CHECK(first != 0);
    CHECK(second != 0);

    ok_in(session, "set w = 2", first);
    ok_in(session, "set w = 3", second);
    ok_in(session, "set w = 4", second);

    ok(session, "undo");
    CHECK(source_of(session, "w") == "2");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}

TEST(commands_without_a_gesture_stay_separate_steps) {
    Session session = memory_session();
    ok(session, "param w = 1");
    ok(session, "set w = 2");
    ok(session, "set w = 3");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "2");
}

TEST(a_command_without_the_gesture_ends_it) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    ok(session, "param h = 7");
    ok_in(session, "set w = 3", gesture);

    ok(session, "undo");
    CHECK(source_of(session, "w") == "2");
    CHECK(source_of(session, "h") == "7");
    ok(session, "undo");
    CHECK(source_of(session, "h") == "-");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}

TEST(an_undo_ends_the_gesture) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");

    ok_in(session, "set w = 3", gesture);
    CHECK(source_of(session, "w") == "3");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}

TEST(a_failed_command_in_a_gesture_changes_nothing_and_does_not_end_it) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    const Outcome failed = session.execute_line("set nothing = 5", gesture);
    CHECK(!failed.ok);
    CHECK(source_of(session, "w") == "2");
    ok_in(session, "set w = 3", gesture);

    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}

TEST(the_gesture_is_not_kept_after_the_command) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    ok_in(session, "set w = 2", gesture);
    ok(session, "set w = 3");
    ok(session, "set w = 4");

    ok(session, "undo");
    CHECK(source_of(session, "w") == "3");
    ok(session, "undo");
    CHECK(source_of(session, "w") == "2");
}

TEST(gesture_ids_are_shared_by_the_windows_of_a_workspace) {
    Session one = memory_session();
    const std::uint64_t first = one.begin_gesture();
    const std::uint64_t second = one.workspace()->begin_gesture();
    CHECK(first != second);
}

TEST(a_drag_on_a_pinned_parameter_is_one_undo_step_and_keeps_the_pin) {
    Session session = memory_session();
    ok(session, "param w = 1");
    ok(session, "pin w min=0 max=10 slider");
    const std::uint64_t gesture = session.begin_gesture();
    for (int value = 2; value <= 8; ++value) {
        ok_in(session, "set w = " + std::to_string(value), gesture);
    }
    CHECK(source_of(session, "w") == "8");

    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
    CHECK(session.document().controls().size() == 1);
    CHECK(session.document().controls()[0].widget == core::ControlWidget::Slider);
}

TEST(commands_through_execute_with_a_gesture_merge_too) {
    Session session = memory_session();
    ok(session, "param w = 1");
    const std::uint64_t gesture = session.begin_gesture();
    const cmd::ParseOutcome first = cmd::parse_line("set w = 2");
    const cmd::ParseOutcome second = cmd::parse_line("set w = 3");
    CHECK(first.ok());
    CHECK(second.ok());
    if (!first.command.has_value() || !second.command.has_value()) {
        return;
    }
    CHECK(session.execute(*first.command, gesture).ok);
    CHECK(session.execute(*second.command, gesture).ok);

    ok(session, "undo");
    CHECK(source_of(session, "w") == "1");
}
