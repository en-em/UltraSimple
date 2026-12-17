#include "ui/viewer.hpp"

#include <glad/glad.h>
// glad must come before GLFW.
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "geom/bounds.hpp"
#include "geom/camera.hpp"
#include "geom/scene_bounds.hpp"
#include "ui/renderer.hpp"

namespace ultrasimple::ui {
namespace {

// How far the mouse moves the camera.
constexpr double kOrbitDegreesPerPixel = 0.4;
constexpr double kDragZoomPerPixel = 0.01;     // ctrl-drag, as a power of e
constexpr double kWheelZoomPerNotch = 0.15;    // as a power of e

std::string g_glfw_error;

void remember_glfw_error(int /*code*/, const char* description) {
    g_glfw_error = description != nullptr ? description : "unknown error";
}

ViewerResult failure(const std::string& what) {
    std::string message = what;
    if (!g_glfw_error.empty()) {
        message += ": " + g_glfw_error;
    }
    return ViewerResult{false, message};
}

// Mouse and keys that move the camera, ignored while a widget wants them:
// drag turns the model (about the vertical axis and tilting), shift-drag pans,
// the wheel or ctrl-drag zooms, F fits the model, Home also returns to the
// default direction.
void control_camera(geom::Camera& camera, const geom::Bounds& bounds, double aspect) {
    const ImGuiIO& io = ImGui::GetIO();

    if (!io.WantCaptureKeyboard) {
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) {
            camera.fit(bounds, aspect);
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Home, false)) {
            camera.reset(bounds, aspect);
        }
    }
    if (io.WantCaptureMouse) {
        return;
    }

    if (io.MouseWheel != 0.0f) {
        camera.zoom(std::exp(-static_cast<double>(io.MouseWheel) * kWheelZoomPerNotch));
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        return;
    }
    const double dx = static_cast<double>(io.MouseDelta.x);
    const double dy = static_cast<double>(io.MouseDelta.y);
    if (dx == 0.0 && dy == 0.0) {
        return;
    }
    if (io.KeyShift) {
        camera.pan(dx, dy, static_cast<double>(io.DisplaySize.y));
    } else if (io.KeyCtrl) {
        camera.zoom(std::exp(dy * kDragZoomPerPixel));
    } else {
        camera.orbit(-dx * kOrbitDegreesPerPixel, dy * kOrbitDegreesPerPixel);
    }
}

void draw_overlay(const ViewerInfo& info) {
    constexpr std::size_t kMaxWarnings = 5;

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.6f);
    if (ImGui::Begin("overlay", nullptr, flags)) {
        ImGui::Text("%s", info.file.c_str());
        ImGui::Text("%.0f frames per second", static_cast<double>(ImGui::GetIO().Framerate));
        ImGui::Text("%zu of %zu shape(s) drawn", info.scene.shapes.size(),
                    std::max(info.scene.shape_total, info.scene.shapes.size()));
        const std::size_t shown = std::min(info.warnings.size(), kMaxWarnings);
        for (std::size_t i = 0; i < shown; ++i) {
            ImGui::TextUnformatted(("warning: " + info.warnings[i]).c_str());
        }
        if (info.warnings.size() > shown) {
            ImGui::Text("... and %zu more warning(s)", info.warnings.size() - shown);
        }
        ImGui::TextUnformatted("Drag: rotate   Shift-drag: pan   Wheel or Ctrl-drag: zoom");
        ImGui::TextUnformatted("F: fit   Home: default view   Esc: close");
    }
    ImGui::End();
}

double aspect_of(int width, int height) {
    return height > 0 ? static_cast<double>(width) / static_cast<double>(height) : 1.0;
}

}  // namespace

ViewerResult run_viewer(const ViewerInfo& info) {
    g_glfw_error.clear();
    glfwSetErrorCallback(remember_glfw_error);
    if (glfwInit() == GLFW_FALSE) {
        return failure("cannot start the window system (is a display available?)");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);  // required on macOS

    GLFWwindow* window = glfwCreateWindow(1280, 800, info.title.c_str(), nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return failure("cannot open a window with an OpenGL 3.3 context");
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) == 0) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return failure("cannot load the OpenGL functions");
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    ViewerResult result;
    {
        // The renderer must be destroyed while the OpenGL context still exists.
        Renderer renderer;
        if (!renderer.ok()) {
            result = ViewerResult{false, "cannot set up drawing: " + renderer.error()};
        } else {
            renderer.set_scene(info.scene);

            const geom::Bounds bounds = geom::scene_bounds(info.scene);
            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            geom::Camera camera = geom::Camera::fitted(bounds, aspect_of(width, height));

            while (glfwWindowShouldClose(window) == GLFW_FALSE) {
                glfwPollEvents();
                if (!ImGui::GetIO().WantCaptureKeyboard &&
                    glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                    glfwSetWindowShouldClose(window, GLFW_TRUE);
                }

                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();

                glfwGetFramebufferSize(window, &width, &height);
                const double aspect = aspect_of(width, height);
                control_camera(camera, bounds, aspect);
                draw_overlay(info);
                ImGui::Render();

                glViewport(0, 0, width, height);
                glClearColor(0.12f, 0.13f, 0.15f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                renderer.draw(camera.view(aspect));
                ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
                glfwSwapBuffers(window);
            }
        }
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return result;
}

}  // namespace ultrasimple::ui
