#pragma once

#include <string>
#include <vector>

#include "app/edit_shell.hpp"
#include "cmd/session.hpp"
#include "ui/viewer.hpp"

namespace ultrasimple::app {

// Connects the window to an editing session: lines typed in the window go to
// the same shell as in 'edit', and the scene is rebuilt from the session's
// model when it changes.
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

private:
    cmd::Session session_;
    EditShell shell_;
};

}  // namespace ultrasimple::app
