#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "geom/scene.hpp"

namespace ultrasimple::ui {

// What the window shows. It holds no graphics types, so code that does not
// need a window can include this header.
struct ViewerInfo {
    std::string title;  // window title
    std::string file;   // model file name shown in the overlay
    std::size_t shape_count = 0;  // shapes in the model, drawn or not
    geom::Scene scene;            // what is drawn
    std::vector<std::string> warnings;  // load and scene warnings
};

struct ViewerResult {
    bool ok = true;
    std::string error;  // one line, set when `ok` is false
};

// Opens a window (OpenGL 3.3 core, GLFW, Dear ImGui), draws the scene and runs
// the render loop until the window is closed or Escape is pressed. Returns an
// error instead of crashing when there is no display or no suitable OpenGL
// context.
[[nodiscard]] ViewerResult run_viewer(const ViewerInfo& info);

}  // namespace ultrasimple::ui
