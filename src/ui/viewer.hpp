#pragma once

#include <string>
#include <vector>

#include "geom/scene.hpp"
#include "ui/console.hpp"

namespace ultrasimple::ui {

// The reply to one line typed in the window.
struct CommandReply {
    std::vector<ConsoleLine> lines;  // what to show in the output overlay
    bool quit = false;               // close the window
    bool model_changed = false;      // build the scene again
};

// The scene of the model as it is now, and the warnings that go with it.
struct SceneUpdate {
    geom::Scene scene;
    std::vector<std::string> warnings;
};

// What the window needs from the model it shows and edits. It is implemented
// outside the window code, so this header holds no graphics types and no
// knowledge of editing sessions.
class EditorBackend {
public:
    virtual ~EditorBackend() = default;

    // Runs one line of the edit language (or answers its open question).
    virtual CommandReply submit(const std::string& line) = 0;

    // The scene of the model in its current state.
    virtual SceneUpdate build_scene() = 0;

    [[nodiscard]] virtual bool has_unsaved_changes() const = 0;
};

struct ViewerInfo {
    std::string title;  // window title
    std::string file;   // model file name shown in the overlay
    EditorBackend* editor = nullptr;  // not owned; must outlive run_viewer
};

struct ViewerResult {
    bool ok = true;
    std::string error;  // one line, set when `ok` is false
};

// Opens a window (OpenGL 3.3 core, GLFW, Dear ImGui), draws the model and runs
// the render loop. Typing a letter or digit opens a command field at the bottom
// and what the commands print appears in an overlay. Escape closes the field,
// then the overlay, then the window. Returns an error instead of crashing when
// there is no display or no suitable OpenGL context.
[[nodiscard]] ViewerResult run_viewer(const ViewerInfo& info);

}  // namespace ultrasimple::ui
