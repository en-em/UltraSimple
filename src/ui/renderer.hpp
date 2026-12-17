#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "geom/scene.hpp"
#include "geom/view.hpp"

namespace ultrasimple::ui {

// Draws a geom::Scene with OpenGL 3.3 core: lit meshes, a ground grid and the
// axes, seen through the view it is given. Opacity is ignored for now (every
// shape is drawn solid); see issue #52.
//
// Every member needs the OpenGL context that was current when the renderer was
// created.
class Renderer {
public:
    // Compiles the shaders. Check ok() afterwards.
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    [[nodiscard]] bool ok() const noexcept;
    [[nodiscard]] const std::string& error() const noexcept;

    // Uploads the meshes of `scene`, replacing the previous scene.
    void set_scene(const geom::Scene& scene);

    // Draws into the current framebuffer as seen through `view`. The caller
    // sets the viewport and clears the colour and depth buffers.
    void draw(const geom::View& view);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace ultrasimple::ui
