#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "app/edit_shell.hpp"
#include "cmd/session.hpp"
#include "ui/viewer.hpp"

namespace ultrasimple::app {

// Connects the window to an editing session: lines typed in the window go to
// the same shell as in 'edit', and the scene is rebuilt from the session's
// model when it changes, also when another window changed it (the sessions of
// the windows share one workspace).
class SessionEditor : public ui::EditorBackend {
public:
    explicit SessionEditor(cmd::Session session);

    // The shell keeps a reference to the session member.
    SessionEditor(const SessionEditor&) = delete;
    SessionEditor& operator=(const SessionEditor&) = delete;
    SessionEditor(SessionEditor&&) = delete;
    SessionEditor& operator=(SessionEditor&&) = delete;

    ui::CommandReply submit(const std::string& line) override;
    ui::SceneUpdate build_scene() override;
    [[nodiscard]] bool has_unsaved_changes() const override { return session_.dirty(); }

    // An editor on a new session of the same workspace: the model that `what`
    // names, a submodel or a file (see Session::new_window). The reason is in
    // `error` if there is none.
    ui::NewWindow open_window(const std::string& what) override;

    // The workspace's change count: it grows with every edit, undo and redo in
    // any window.
    [[nodiscard]] std::uint64_t content_version() const override;

private:
    cmd::Session session_;
    EditShell shell_;
};

}  // namespace ultrasimple::app
