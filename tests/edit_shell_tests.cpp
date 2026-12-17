#include <filesystem>
#include <string>

#include "app/edit_shell.hpp"
#include "cmd/session.hpp"
#include "core/document.hpp"
#include "test_framework.hpp"

using ultrasimple::app::EditShell;
using ultrasimple::cmd::Session;
using ultrasimple::core::Document;

namespace {

Session new_session() { return Session(Document(), std::filesystem::path()); }

bool has_kind(const EditShell::Result& result, EditShell::Kind kind) {
    for (const EditShell::Line& line : result.lines) {
        if (line.kind == kind) {
            return true;
        }
    }
    return false;
}

bool says(const EditShell::Result& result, const std::string& text) {
    for (const EditShell::Line& line : result.lines) {
        if (line.text.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(a_command_changes_the_model_and_says_so) {
    Session session = new_session();
    EditShell shell(session);
    const EditShell::Result result = shell.submit("box top size=(1, 1, 1)");
    CHECK(!has_kind(result, EditShell::Kind::Error));
    CHECK(result.changed);
    CHECK(!result.quit);
    CHECK(session.document().shape_count() == 1);
}

TEST(an_unknown_command_is_an_error_and_changes_nothing) {
    Session session = new_session();
    EditShell shell(session);
    const EditShell::Result result = shell.submit("frobnicate");
    CHECK(has_kind(result, EditShell::Kind::Error));
    CHECK(!result.changed);
    CHECK(session.document().shape_count() == 0);
}

TEST(a_blank_line_does_nothing) {
    Session session = new_session();
    EditShell shell(session);
    for (const char* line : {"", "   "}) {
        const EditShell::Result result = shell.submit(line);
        CHECK(result.lines.empty());
        CHECK(!result.changed);
        CHECK(!result.quit);
    }
}

TEST(list_does_not_change_the_model) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("box a size=(1, 1, 1)").changed);
    const EditShell::Result result = shell.submit("list");
    CHECK(!result.changed);
    CHECK(!has_kind(result, EditShell::Kind::Error));
}

TEST(undo_changes_the_model_back) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("box a size=(1, 1, 1)").changed);
    const EditShell::Result result = shell.submit("undo");
    CHECK(result.changed);
    CHECK(session.document().shape_count() == 0);
}

TEST(quit_without_changes_leaves_at_once) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("quit").quit);
}

TEST(quit_with_unsaved_changes_warns_once) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("param w = 2").changed);
    const EditShell::Result warning = shell.submit("quit");
    CHECK(!warning.quit);
    CHECK(says(warning, "unsaved changes"));
    CHECK(shell.submit("quit").quit);
}

TEST(another_command_makes_quit_warn_again) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("param w = 2").changed);
    CHECK(!shell.submit("quit").quit);
    CHECK(!shell.submit("list").quit);
    CHECK(!shell.submit("quit").quit);
    CHECK(shell.submit("quit").quit);
}

TEST(deleting_something_that_others_use_asks_and_waits_for_the_answer) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("param w = 2").changed);
    CHECK(shell.submit("box b size=(w, 1, 1)").changed);

    const EditShell::Result question = shell.submit("delete w");
    CHECK(question.awaiting_answer);
    CHECK(shell.awaiting_answer());
    CHECK(has_kind(question, EditShell::Kind::Question));
    CHECK(!question.changed);
    CHECK(session.document().parameter_count() == 1);

    const EditShell::Result no = shell.submit("n");
    CHECK(says(no, "Nothing was deleted"));
    CHECK(!shell.awaiting_answer());
    CHECK(!no.changed);
    CHECK(session.document().parameter_count() == 1);
}

TEST(answering_yes_deletes_what_was_asked_about) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("param w = 2").changed);
    CHECK(shell.submit("box b size=(w, 1, 1)").changed);
    CHECK(shell.submit("delete w").awaiting_answer);

    const EditShell::Result yes = shell.submit("yes");
    CHECK(!has_kind(yes, EditShell::Kind::Error));
    CHECK(yes.changed);
    CHECK(!shell.awaiting_answer());
    CHECK(session.document().parameter_count() == 0);
}

TEST(no_answer_counts_as_no) {
    Session session = new_session();
    EditShell shell(session);
    CHECK(shell.submit("param w = 2").changed);
    CHECK(shell.submit("box b size=(w, 1, 1)").changed);
    CHECK(shell.submit("delete w").awaiting_answer);

    const EditShell::Result result = shell.decline();
    CHECK(says(result, "Nothing was deleted"));
    CHECK(!shell.awaiting_answer());
    CHECK(session.document().parameter_count() == 1);
}
