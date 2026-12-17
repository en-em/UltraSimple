#include "ui/viewer.hpp"

#include <glad/glad.h>
// glad must come before GLFW.
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>

#include "geom/bounds.hpp"
#include "geom/camera.hpp"
#include "geom/scene_bounds.hpp"
#include "ui/console.hpp"
#include "ui/renderer.hpp"

namespace ultrasimple::ui {
namespace {

// How far the mouse moves the camera.
constexpr double kOrbitDegreesPerPixel = 0.4;
constexpr double kDragZoomPerPixel = 0.01;     // ctrl-drag, as a power of e
constexpr double kWheelZoomPerNotch = 0.15;    // as a power of e

constexpr std::size_t kInputSize = 512;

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
// the wheel or ctrl-drag zooms, Ctrl-F fits the model, Home also returns to the
// default direction. No bare letter moves the camera: letters open the command
// field.
void control_camera(geom::Camera& camera, const geom::Bounds& bounds, double aspect) {
    const ImGuiIO& io = ImGui::GetIO();

    if (!io.WantCaptureKeyboard) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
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

void draw_info(const ViewerInfo& info, const SceneUpdate& update, bool unsaved) {
    constexpr std::size_t kMaxWarnings = 5;

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.6f);
    if (ImGui::Begin("overlay", nullptr, flags)) {
        ImGui::Text("%s%s", info.file.c_str(), unsaved ? " (unsaved changes)" : "");
        ImGui::Text("%.0f frames per second", static_cast<double>(ImGui::GetIO().Framerate));
        ImGui::Text("%zu of %zu shape(s) drawn", update.scene.shapes.size(),
                    std::max(update.scene.shape_total, update.scene.shapes.size()));
        const std::size_t shown = std::min(update.warnings.size(), kMaxWarnings);
        for (std::size_t i = 0; i < shown; ++i) {
            ImGui::TextUnformatted(("warning: " + update.warnings[i]).c_str());
        }
        if (update.warnings.size() > shown) {
            ImGui::Text("... and %zu more warning(s)", update.warnings.size() - shown);
        }
        ImGui::TextUnformatted("Drag: rotate   Shift-drag: pan   Wheel or Ctrl-drag: zoom");
        ImGui::TextUnformatted("Ctrl-F: fit   Home: default view   Type: enter a command");
        ImGui::TextUnformatted("Esc: close the field, then the output, then the window");
    }
    ImGui::End();
}

ImVec4 colour_of(LineKind kind) {
    switch (kind) {
        case LineKind::Command: return ImVec4(0.60f, 0.80f, 1.00f, 1.0f);
        case LineKind::Error: return ImVec4(1.00f, 0.40f, 0.40f, 1.0f);
        case LineKind::Note: return ImVec4(1.00f, 0.85f, 0.40f, 1.0f);
        case LineKind::Question: return ImVec4(1.00f, 0.85f, 0.40f, 1.0f);
        case LineKind::Output: break;
    }
    return ImVec4(0.92f, 0.92f, 0.92f, 1.0f);
}

// The output of the commands: a window that can be moved, resized by its edges
// and corners, and closed. Its place and size are kept while the viewer runs.
void draw_output(Console& console) {
    if (!console.overlay_open()) {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    bool open = true;
    ImGui::SetNextWindowPos(ImVec2(10.0f, io.DisplaySize.y - 60.0f), ImGuiCond_FirstUseEver,
                            ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x * 0.6f, 240.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.85f);
    if (ImGui::Begin("Output", &open, ImGuiWindowFlags_NoSavedSettings)) {
        for (const ConsoleLine& line : console.lines()) {
            if (line.text.empty()) {
                ImGui::NewLine();
                continue;
            }
            ImGui::PushStyleColor(ImGuiCol_Text, colour_of(line.kind));
            ImGui::TextWrapped("%s", line.text.c_str());
            ImGui::PopStyleColor();
        }
        if (console.take_scroll_request()) {
            ImGui::SetScrollHereY(1.0f);
        }
    }
    ImGui::End();
    if (!open) {
        console.close_overlay();
    }
}

struct InputCallbackState {
    Console* console = nullptr;
    bool* cursor_to_end = nullptr;
};

int input_callback(ImGuiInputTextCallbackData* data) {
    InputCallbackState* state = static_cast<InputCallbackState*>(data->UserData);
    if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways) {
        if (*state->cursor_to_end) {
            data->CursorPos = data->BufTextLen;
            data->SelectionStart = data->BufTextLen;
            data->SelectionEnd = data->BufTextLen;
            *state->cursor_to_end = false;
        }
    } else if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
        const std::string current(data->Buf, static_cast<std::size_t>(data->BufTextLen));
        const std::string text = data->EventKey == ImGuiKey_UpArrow
                                     ? state->console->history_up(current)
                                     : state->console->history_down();
        data->DeleteChars(0, data->BufTextLen);
        data->InsertChars(0, text.c_str());
    }
    return 0;
}

// The command field along the bottom of the window. Returns the line when Enter
// was pressed.
std::optional<std::string> draw_field(Console& console, std::array<char, kInputSize>& buffer,
                                      bool& focus, bool& cursor_to_end) {
    if (!console.field_open()) {
        return std::nullopt;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const float height = ImGui::GetFrameHeight() + 2.0f * ImGui::GetStyle().WindowPadding.y;
    ImGui::SetNextWindowPos(ImVec2(0.0f, io.DisplaySize.y), ImGuiCond_Always, ImVec2(0.0f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, height), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.9f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings;

    std::optional<std::string> entered;
    if (ImGui::Begin("command field", nullptr, flags)) {
        InputCallbackState state{&console, &cursor_to_end};
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(">");
        ImGui::SameLine();
        ImGui::PushItemWidth(-1.0f);
        if (focus) {
            ImGui::SetKeyboardFocusHere();
            focus = false;
        }
        const ImGuiInputTextFlags text_flags = ImGuiInputTextFlags_EnterReturnsTrue |
                                               ImGuiInputTextFlags_CallbackHistory |
                                               ImGuiInputTextFlags_CallbackAlways;
        if (ImGui::InputText("##command", buffer.data(), buffer.size(), text_flags, input_callback,
                             &state)) {
            entered = std::string(buffer.data());
            buffer[0] = '\0';
            focus = true;  // stay in the field for the next command
        }
        ImGui::PopItemWidth();
    }
    ImGui::End();
    return entered;
}

double aspect_of(int width, int height) {
    return height > 0 ? static_cast<double>(width) / static_cast<double>(height) : 1.0;
}

bool is_blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

void append_to(std::array<char, kInputSize>& buffer, char character) {
    const std::size_t length = std::strlen(buffer.data());
    if (length + 1 < buffer.size()) {
        buffer[length] = character;
        buffer[length + 1] = '\0';
    }
}

}  // namespace

ViewerResult run_viewer(const ViewerInfo& info) {
    if (info.editor == nullptr) {
        return ViewerResult{false, "there is no model to show"};
    }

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
            EditorBackend& editor = *info.editor;
            SceneUpdate update = editor.build_scene();
            renderer.set_scene(update.scene);
            geom::Bounds bounds = geom::scene_bounds(update.scene);

            int width = 0;
            int height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            geom::Camera camera = geom::Camera::fitted(bounds, aspect_of(width, height));

            Console console;
            std::array<char, kInputSize> buffer{};
            bool focus_field = false;
            bool cursor_to_end = false;
            bool close_warned = false;
            bool escape_was_down = false;
            bool leave = false;

            // Closing with unsaved changes asks first, once, like 'quit' in edit.
            const auto may_close = [&]() {
                if (editor.has_unsaved_changes() && !close_warned) {
                    console.add_text(LineKind::Note,
                                     "You have unsaved changes. Type 'save' to keep them, or close "
                                     "the window again to leave without saving.");
                    close_warned = true;
                    return false;
                }
                return true;
            };

            while (!leave) {
                glfwPollEvents();
                if (glfwWindowShouldClose(window) == GLFW_TRUE) {
                    glfwSetWindowShouldClose(window, GLFW_FALSE);
                    if (may_close()) {
                        break;
                    }
                }

                ImGui_ImplOpenGL3_NewFrame();
                ImGui_ImplGlfw_NewFrame();
                ImGui::NewFrame();
                ImGuiIO& io = ImGui::GetIO();

                // A letter or digit typed while no text field has the keyboard
                // opens the command field, or, if it is open but lost the keyboard
                // (after a click elsewhere), gives it back. The character and the
                // ones typed with it are added at the end of what is in the field.
                // `field_open` is passed as false on purpose: an open field that
                // has lost the keyboard takes typing back.
                if (!console.field_open() || !io.WantTextInput) {
                    const bool modifier = io.KeyCtrl || io.KeyAlt || io.KeySuper;
                    bool taken = false;
                    for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
                        const unsigned int character =
                            static_cast<unsigned int>(io.InputQueueCharacters[i]);
                        if (!taken) {
                            if (opens_field(character, false, io.WantTextInput, modifier)) {
                                taken = true;
                                if (!console.field_open()) {
                                    console.open_field();
                                    buffer.fill('\0');
                                }
                                append_to(buffer, static_cast<char>(character));
                            }
                        } else if (character >= 32 && character < 127) {
                            append_to(buffer, static_cast<char>(character));
                        }
                    }
                    if (taken) {
                        focus_field = true;
                        cursor_to_end = true;
                        io.InputQueueCharacters.resize(0);
                    }
                }

                const bool escape_down = glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS;
                if (escape_down && !escape_was_down) {
                    switch (console.press_escape()) {
                        case Console::EscapeAction::ClosedField:
                            buffer.fill('\0');
                            break;
                        case Console::EscapeAction::ClosedOverlay:
                            break;
                        case Console::EscapeAction::CloseWindow:
                            if (may_close()) {
                                leave = true;
                            }
                            break;
                    }
                }
                escape_was_down = escape_down;

                glfwGetFramebufferSize(window, &width, &height);
                const double aspect = aspect_of(width, height);
                control_camera(camera, bounds, aspect);

                draw_info(info, update, editor.has_unsaved_changes());
                draw_output(console);
                const std::optional<std::string> entered =
                    draw_field(console, buffer, focus_field, cursor_to_end);

                if (entered.has_value() && !is_blank(*entered)) {
                    console.add_text(LineKind::Command, "> " + *entered);
                    console.remember(*entered);
                    close_warned = false;

                    const CommandReply reply = editor.submit(*entered);
                    console.add_lines(reply.lines);
                    if (reply.model_changed) {
                        update = editor.build_scene();
                        renderer.set_scene(update.scene);
                        bounds = geom::scene_bounds(update.scene);
                    }
                    if (reply.quit) {
                        leave = true;
                    }
                }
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
