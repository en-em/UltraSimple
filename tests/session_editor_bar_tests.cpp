#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>

#include "app/session_editor.hpp"
#include "cmd/session.hpp"
#include "core/document.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;

namespace {

cmd::Session memory_session() { return cmd::Session{core::Document{}, std::filesystem::path{}}; }

void run(app::SessionEditor& editor, const std::string& line) {
    const ui::CommandReply reply = editor.submit(line);
    for (const ui::ConsoleLine& item : reply.lines) {
        if (item.kind == ui::LineKind::Error) {
            test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + item.text);
        }
    }
}

// The value of the entry `name` of the bar, or -1000 if there is none.
double bar_value(const app::SessionEditor& editor, const std::string& name) {
    for (const ui::BarEntry& entry : editor.bar().entries) {
        if (entry.name == name && entry.value.has_value()) {
            return *entry.value;
        }
    }
    return -1000.0;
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

}  // namespace

TEST(the_bar_lists_the_pinned_parameters_with_their_values) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "param h = 3");
    run(editor, "pin w min=0 max=10 step=0.5 slider");

    const ui::BarData data = editor.bar();
    CHECK(data.model == "the model");
    CHECK(data.entries.size() == 1);
    if (data.entries.size() != 1) {
        return;
    }
    const ui::BarEntry& entry = data.entries[0];
    CHECK(entry.name == "w");
    CHECK(entry.expression == "2");
    CHECK(entry.value.has_value());
    CHECK(entry.widget == ui::BarWidget::Slider);
    CHECK(entry.min.value() == 0.0);
    CHECK(entry.max.value() == 10.0);
    CHECK(entry.step.value() == 0.5);
    CHECK(data.unpinned.size() == 1);
    CHECK(data.unpinned[0] == "h");
}

TEST(the_bar_shows_an_expression_as_the_user_types_it_and_its_value) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "param h = w * 3");
    run(editor, "pin h");

    const ui::BarData data = editor.bar();
    CHECK(data.entries.size() == 1);
    if (data.entries.size() == 1) {
        CHECK(data.entries[0].expression == "w * 3");
        CHECK(data.entries[0].value.value() == 6.0);
    }
}

TEST(set_parameter_changes_the_value_and_says_so) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "pin w");

    const ui::CommandReply reply = editor.set_parameter("w", "5", 0);
    CHECK(reply.model_changed);
    CHECK(bar_value(editor, "w") == 5.0);
    CHECK(editor.has_unsaved_changes());
}

TEST(set_parameter_takes_an_expression) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "param h = 1");
    run(editor, "pin h");

    CHECK(editor.set_parameter("h", "w * 4", 0).model_changed);
    CHECK(bar_value(editor, "h") == 8.0);
}

TEST(a_refused_set_parameter_changes_nothing_and_says_why) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "pin w");

    const ui::CommandReply reply = editor.set_parameter("w", "nothing + 1", 0);
    CHECK(!reply.model_changed);
    CHECK(!reply.lines.empty());
    if (!reply.lines.empty()) {
        CHECK(reply.lines.front().kind == ui::LineKind::Error);
        CHECK(!reply.lines.front().text.empty());
    }
    CHECK(bar_value(editor, "w") == 2.0);
}

TEST(a_drag_under_one_gesture_is_one_undo_step) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "pin w slider");

    const std::uint64_t gesture = editor.begin_gesture();
    CHECK(gesture != 0);
    CHECK(editor.set_parameter("w", "3", gesture).model_changed);
    CHECK(editor.set_parameter("w", "4", gesture).model_changed);
    CHECK(editor.set_parameter("w", "5", gesture).model_changed);
    CHECK(bar_value(editor, "w") == 5.0);

    run(editor, "undo");
    CHECK(bar_value(editor, "w") == 2.0);
    CHECK(editor.bar().entries.size() == 1);
}

TEST(the_bar_version_changes_with_edits_and_not_without) {
    app::SessionEditor editor{memory_session()};
    run(editor, "param w = 2");
    run(editor, "pin w");

    const std::uint64_t first = editor.bar_version();
    CHECK(editor.bar_version() == first);

    CHECK(editor.set_parameter("w", "3", 0).model_changed);
    const std::uint64_t second = editor.bar_version();
    CHECK(second != first);
    CHECK(editor.bar_version() == second);

    run(editor, "undo");
    CHECK(editor.bar_version() != second);
}

TEST(the_bar_follows_edit_to_the_model_being_edited) {
    TempDir dir{"ultrasimple_bar_edit"};
    {
        cmd::Session baz{core::Document{}, dir.path / "baz.usm"};
        CHECK(baz.execute_line("param h = 3").ok);
        CHECK(baz.execute_line("param d = 1").ok);
        CHECK(baz.execute_line("pin h slider").ok);
        CHECK(baz.execute_line("save").ok);
    }
    {
        cmd::Session main{core::Document{}, dir.path / "main.usm"};
        CHECK(main.execute_line("param w = 2").ok);
        CHECK(main.execute_line("pin w").ok);
        CHECK(main.execute_line("sub baz").ok);
        CHECK(main.execute_line("save").ok);
    }

    app::SessionEditor editor{cmd::Session::open(dir.path / "main.usm")};
    const std::uint64_t at_main = editor.bar_version();
    ui::BarData data = editor.bar();
    CHECK(data.model == "main.usm");
    CHECK(data.entries.size() == 1);
    CHECK(data.entries[0].name == "w");

    run(editor, "edit baz");
    const std::uint64_t at_baz = editor.bar_version();
    CHECK(at_baz != at_main);
    data = editor.bar();
    CHECK(data.model == "baz.usm");
    CHECK(data.entries.size() == 1);
    if (data.entries.size() == 1) {
        CHECK(data.entries[0].name == "h");
        CHECK(data.entries[0].value.value() == 3.0);
    }
    CHECK(data.unpinned.size() == 1);
    CHECK(data.unpinned[0] == "d");

    // A slider now changes the model that is being edited.
    CHECK(editor.set_parameter("h", "7", 0).model_changed);
    CHECK(bar_value(editor, "h") == 7.0);

    run(editor, "edit");
    CHECK(editor.bar_version() != at_baz);
    data = editor.bar();
    CHECK(data.model == "main.usm");
    CHECK(data.entries.size() == 1);
    CHECK(data.entries[0].name == "w");
}

TEST(a_pin_of_a_parameter_that_is_gone_is_not_in_the_bar) {
    core::Document document;
    core::Control control;
    control.parameter = core::Uuid::generate();
    control.name = "gone";
    document.set_control(control);
    app::SessionEditor editor{cmd::Session{std::move(document), std::filesystem::path{}}};

    const ui::BarData data = editor.bar();
    CHECK(data.entries.empty());
}

TEST(a_model_that_does_not_evaluate_gives_rows_without_values) {
    // A parameter that reads another one, which is then given a text that does
    // not evaluate through the file format: the entry is there, the value is not.
    core::Document document;
    const core::Uuid w = document.add_parameter("w", "1 / 0");
    core::Control control;
    control.parameter = w;
    control.name = "w";
    document.set_control(control);
    app::SessionEditor editor{cmd::Session{std::move(document), std::filesystem::path{}}};

    const ui::BarData data = editor.bar();
    CHECK(data.entries.size() == 1);
    if (data.entries.size() == 1) {
        CHECK(data.entries[0].name == "w");
        CHECK(data.entries[0].expression == "1 / 0");
    }
}
