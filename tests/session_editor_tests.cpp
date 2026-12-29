#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

#include "app/session_editor.hpp"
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

}  // namespace

TEST(an_accepted_open_gives_a_request_and_a_second_editor_on_the_same_workspace) {
    TempDir dir{"ultrasimple_editor_open"};
    app::SessionEditor editor{make_main(dir.path)};

    const ui::CommandReply reply = editor.submit("open mid.baz");
    CHECK(reply.open_window == "mid.baz");
    CHECK(!reply.model_changed);
    CHECK(!reply.quit);

    ui::NewWindow window = editor.open_window(reply.open_window);
    CHECK(window.editor != nullptr);
    CHECK(window.error.empty());
    CHECK(window.file == "baz.usm");
    CHECK(contains(window.title, "baz.usm"));
}

TEST(a_path_gives_an_editor_too) {
    TempDir dir{"ultrasimple_editor_open_path"};
    app::SessionEditor editor{make_main(dir.path)};

    ui::NewWindow window = editor.open_window("other.usm");
    CHECK(window.editor != nullptr);
    CHECK(window.file == "other.usm");
}

TEST(a_request_that_cannot_be_met_gives_a_reason_and_no_editor) {
    TempDir dir{"ultrasimple_editor_open_refused"};
    app::SessionEditor editor{make_main(dir.path)};

    ui::NewWindow window = editor.open_window("nothing");
    CHECK(window.editor == nullptr);
    CHECK(!window.error.empty());
}

TEST(the_content_version_follows_edits_made_in_another_window) {
    TempDir dir{"ultrasimple_editor_version"};
    app::SessionEditor editor{make_main(dir.path)};
    ui::NewWindow window = editor.open_window("mid.baz");
    CHECK(window.editor != nullptr);
    if (window.editor == nullptr) {
        return;
    }

    const std::uint64_t before = editor.content_version();
    CHECK(window.editor->content_version() == before);
    CHECK(!editor.has_unsaved_changes());

    const ui::CommandReply reply = window.editor->submit("set h = 7");
    CHECK(reply.model_changed);
    CHECK(editor.content_version() != before);
    CHECK(window.editor->content_version() == editor.content_version());
    CHECK(editor.has_unsaved_changes());

    const std::uint64_t edited = editor.content_version();
    ok_discard:
    (void)editor.submit("list");
    CHECK(editor.content_version() == edited);
    (void)editor.submit("undo");
    CHECK(editor.content_version() != edited);
}

TEST(an_editor_without_windows_support_says_so) {
    class Plain : public ui::EditorBackend {
    public:
        ui::CommandReply submit(const std::string&) override { return {}; }
        ui::SceneUpdate build_scene() override { return {}; }
        [[nodiscard]] bool has_unsaved_changes() const override { return false; }
    };
    Plain plain;
    ui::NewWindow window = plain.open_window("x");
    CHECK(window.editor == nullptr);
    CHECK(!window.error.empty());
    CHECK(plain.content_version() == 0);
}
