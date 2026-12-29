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

    // The editing bar shows the pinned parameters of the ACTIVE model, the one
    // that commands act on, so 'edit' moves the bar to the model being edited
    // (#84). Each value is that of the active model on its own: an override that
    // the viewed model makes of it is not applied here.
    [[nodiscard]] ui::BarData bar() const override;

    // Changes with every change of the workspace and when 'edit' makes another
    // model active. Asking is what notices the change, so it is not const-clean:
    // the state it compares with is mutable.
    [[nodiscard]] std::uint64_t bar_version() const override;

    std::uint64_t begin_gesture() override { return session_.begin_gesture(); }

    // Runs 'set name = text' on the active model under `gesture`.
    ui::CommandReply set_parameter(const std::string& name, const std::string& text,
                                   std::uint64_t gesture) override;

private:
    cmd::Session session_;
    EditShell shell_;

    mutable bool bar_started_ = false;
    mutable std::uint64_t bar_changes_ = 0;
    mutable const void* bar_model_ = nullptr;
    mutable std::uint64_t bar_counter_ = 0;
};

}  // namespace ultrasimple::app
