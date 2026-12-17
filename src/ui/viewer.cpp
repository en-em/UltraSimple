#include "ui/viewer.hpp"

#include <glad/glad.h>
// glad must come before GLFW.
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <string>

#include "ui/renderer.hpp"

namespace ultrasimple::ui {
namespace {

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
        ImGui::TextUnformatted("Esc closes the window");
    }
    ImGui::End();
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

            while (glfwWindowShouldClose(window) == GLFW_FALSE) {
                glfwPollEvents();
                if (!ImGui::GetIO().WantCaptureKeyboard &&
                    glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                    glfwSetWindowShouldClose(window, GLFW_TRUE);
                }

                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();
                draw_overlay(info);
                ImGui::Render();

                int width = 0;
                int height = 0;
                glfwGetFramebufferSize(window, &width, &height);
                glViewport(0, 0, width, height);
                glClearColor(0.12f, 0.13f, 0.15f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                renderer.draw(width, height);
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
