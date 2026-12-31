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
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "geom/bounds.hpp"
#include "geom/camera.hpp"
#include "geom/scene_bounds.hpp"
#include "ui/console.hpp"
#include "ui/control_bar.hpp"
#include "ui/renderer.hpp"

namespace ultrasimple::ui {
namespace {

// How far the mouse moves the camera.
constexpr double kOrbitDegreesPerPixel = 0.4;
constexpr double kDragZoomPerPixel = 0.01;     // ctrl-drag, as a power of e
constexpr double kWheelZoomPerNotch = 0.15;    // as a power of e

constexpr std::size_t kInputSize = 512;

// The width of the fields and sliders of the editing bar.
constexpr float kBarItemWidth = 280.0f;

std::string g_glfw_error;

void remember_glfw_error(int /*code*/, const char* description) {
    g_glfw_error = description != nullptr ? description : "unknown error";
}

std::string with_glfw_error(const std::string& what) {
    std::string message = what;
    if (!g_glfw_error.empty()) {
        message += ": " + g_glfw_error;
    }
    return message;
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
        ImGui::TextUnformatted("Parameters (right): drag a slider or type a value; right-click a name");
        ImGui::TextUnformatted("Esc: close the field, then the output, then this window");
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

// One window: its GLFW window and OpenGL context, its own Dear ImGui context,
// renderer, camera, command field and output. Windows never share GL objects.
// Kept behind a pointer: the GLFW callbacks hold its address.
struct Window {
    GLFWwindow* handle = nullptr;
    ImGuiContext* imgui = nullptr;
    ViewerInfo info;
    std::unique_ptr<EditorBackend> owned;  // null for the window the caller gave
    std::unique_ptr<Renderer> renderer;

    SceneUpdate update;
    std::optional<geom::Bounds> bounds;
    std::optional<geom::Camera> camera;
    std::uint64_t version = 0;  // content_version() the scene was built for

    ControlBar bar;                    // the editing bar of this window
    std::uint64_t bar_version = 0;     // bar_version() the bar was built for
    bool bar_active = false;           // a text widget of the bar has the keyboard

    Console console;
    std::array<char, kInputSize> buffer{};
    bool focus_field = false;
    bool cursor_to_end = false;
    bool close_warned = false;
    bool escape_was_down = false;
    bool closing = false;
    bool vsync = false;
};

// A request from one window for another.
struct PendingOpen {
    Window* from = nullptr;
    std::string what;
};

// GLFW callbacks. Dear ImGui's own callback chaining would hand an event to the
// context that happens to be current, so each callback makes the context of its
// window current first and then calls the backend's handler.
Window* window_of(GLFWwindow* handle) {
    return static_cast<Window*>(glfwGetWindowUserPointer(handle));
}

void on_focus(GLFWwindow* handle, int focused) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_WindowFocusCallback(handle, focused);
    }
}

void on_cursor_enter(GLFWwindow* handle, int entered) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_CursorEnterCallback(handle, entered);
    }
}

void on_cursor_pos(GLFWwindow* handle, double x, double y) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_CursorPosCallback(handle, x, y);
    }
}

void on_mouse_button(GLFWwindow* handle, int button, int action, int mods) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_MouseButtonCallback(handle, button, action, mods);
    }
}

void on_scroll(GLFWwindow* handle, double dx, double dy) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_ScrollCallback(handle, dx, dy);
    }
}

void on_key(GLFWwindow* handle, int key, int scancode, int action, int mods) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_KeyCallback(handle, key, scancode, action, mods);
    }
}

void on_char(GLFWwindow* handle, unsigned int character) {
    if (Window* window = window_of(handle)) {
        ImGui::SetCurrentContext(window->imgui);
        ImGui_ImplGlfw_CharCallback(handle, character);
    }
}

// Builds the scene again and gives it to the renderer.
void rebuild(Window& window) {
    const std::uint64_t version = window.info.editor->content_version();
    window.update = window.info.editor->build_scene();
    window.renderer->set_scene(window.update.scene);
    window.bounds = geom::scene_bounds(window.update.scene);
    window.version = version;
}

// Runs a change that the bar made (a slider moved, a field accepted) and tells
// the bar how it went. The slider's steps run under the gesture of the drag.
void run_change(Window& window, std::size_t index, const BarChange& change) {
    const CommandReply reply = window.info.editor->set_parameter(change.name, change.text,
                                                                 window.bar.gesture());
    const std::string message = reply.lines.empty() ? std::string() : reply.lines.front().text;
    window.bar.report(index, reply.model_changed, reply.model_changed ? std::string() : message);
    if (reply.model_changed) {
        rebuild(window);
    }
}

// Runs a line that a menu of the bar gives, like a line typed in the command
// field: it is echoed and its output goes to the output window.
void run_menu_line(Window& window, const std::string& line) {
    if (line.empty()) {
        return;
    }
    window.console.add_text(LineKind::Command, "> " + line);
    window.close_warned = false;
    const CommandReply reply = window.info.editor->submit(line);
    window.console.add_lines(reply.lines);
    if (reply.model_changed) {
        rebuild(window);
    }
}

// The editing bar: a panel at the top right with the pinned parameters of the
// model that commands act on. Returns true while a text widget of the bar has
// the keyboard, so that typing in it is not taken for a command.
bool draw_bar(Window& window) {
    ControlBar& bar = window.bar;
    if (bar.rows().empty() && bar.unpinned().empty()) {
        return false;
    }

    bool text_active = false;
    std::optional<std::string> menu_line;
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 10.0f, 10.0f), ImGuiCond_Always,
                            ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.8f);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                                   ImGuiWindowFlags_AlwaysAutoResize |
                                   ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    if (ImGui::Begin("parameters", nullptr, flags)) {
        ImGui::TextUnformatted(("Parameters - " + bar.model()).c_str());
        ImGui::Separator();

        for (std::size_t i = 0; i < bar.rows().size(); ++i) {
            const BarRow row = bar.rows()[i];  // a copy: the bar changes while it is drawn
            ImGui::PushID(static_cast<int>(i));

            ImGui::Selectable(row.name.c_str(), false, ImGuiSelectableFlags_None,
                              ImVec2(kBarItemWidth, 0.0f));
            if (ImGui::BeginPopupContextItem("row menu")) {
                if (ImGui::MenuItem("Slider only", nullptr, row.widget == BarWidget::Slider)) {
                    menu_line = bar.pin_line(i, BarWidget::Slider);
                }
                if (ImGui::MenuItem("Field only", nullptr, row.widget == BarWidget::Field)) {
                    menu_line = bar.pin_line(i, BarWidget::Field);
                }
                if (ImGui::MenuItem("Slider and field", nullptr, row.widget == BarWidget::Both)) {
                    menu_line = bar.pin_line(i, BarWidget::Both);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Unpin")) {
                    menu_line = bar.unpin_line(i);
                }
                ImGui::EndPopup();
            }

            if (row.show_slider()) {
                double value = row.value;
                double low = row.min;
                double high = row.max;
                ImGui::SetNextItemWidth(kBarItemWidth);
                if (ImGui::SliderScalar("##slider", ImGuiDataType_Double, &value, &low, &high,
                                        "%.4g")) {
                    run_change(window, i, bar.slide_to(i, value));
                }
                if (ImGui::IsItemActive()) {
                    text_active = true;
                }
                if (ImGui::IsItemDeactivated()) {
                    bar.end_slide(i);
                }
            }

            if (row.show_field()) {
                std::array<char, kInputSize> text{};
                std::strncpy(text.data(), row.text.c_str(), text.size() - 1);
                ImGui::SetNextItemWidth(kBarItemWidth);
                if (ImGui::InputText("##field", text.data(), text.size(),
                                     ImGuiInputTextFlags_AutoSelectAll)) {
                    bar.edit_text(i, std::string(text.data()));
                }
                if (ImGui::IsItemActive()) {
                    text_active = true;
                }
                if (ImGui::IsItemDeactivated()) {
                    const bool escaped = ImGui::IsKeyPressed(ImGuiKey_Escape, false);
                    if (!escaped && ImGui::IsItemDeactivatedAfterEdit()) {
                        if (const std::optional<BarChange> change = bar.commit_text(i)) {
                            run_change(window, i, *change);
                        }
                    } else {
                        bar.cancel_text(i);
                    }
                }
            }

            if (!row.error.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, colour_of(LineKind::Error));
                ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + kBarItemWidth);
                ImGui::TextWrapped("%s", row.error.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
            ImGui::PopID();
        }

        if (bar.rows().empty()) {
            ImGui::TextDisabled("nothing is pinned");
        }
        if (ImGui::SmallButton("+")) {
            ImGui::OpenPopup("pin parameter");
        }
        if (ImGui::BeginPopup("pin parameter")) {
            if (bar.unpinned().empty()) {
                ImGui::TextDisabled("every parameter is pinned");
            }
            for (const std::string& name : bar.unpinned()) {
                if (ImGui::MenuItem(name.c_str())) {
                    menu_line = "pin " + name;
                }
            }
            ImGui::EndPopup();
        }
    }
    ImGui::End();

    if (menu_line.has_value()) {
        run_menu_line(window, *menu_line);
    }
    return text_active;
}

// Releases everything of a window, in the order the libraries need: the
// renderer while its OpenGL context exists, then the backends and the Dear ImGui
// context, then the GLFW window.
void destroy_window(Window& window) {
    if (window.handle == nullptr) {
        return;
    }
    glfwMakeContextCurrent(window.handle);
    if (window.imgui != nullptr) {
        ImGui::SetCurrentContext(window.imgui);
    }
    window.renderer.reset();
    if (window.imgui != nullptr) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext(window.imgui);
        window.imgui = nullptr;
    }
    glfwDestroyWindow(window.handle);
    window.handle = nullptr;
}

// Opens a window on `info.editor`, which the window owns when `owned` is set.
// The first window also loads the OpenGL functions. Returns null with `error`
// set, one line, if anything fails; nothing is left behind then.
std::unique_ptr<Window> create_window(const ViewerInfo& info, std::unique_ptr<EditorBackend> owned,
                                      bool first, std::string& error) {
    GLFWwindow* handle = glfwCreateWindow(1280, 800, info.title.c_str(), nullptr, nullptr);
    if (handle == nullptr) {
        error = with_glfw_error("cannot open a window with an OpenGL 3.3 context");
        return nullptr;
    }
    glfwMakeContextCurrent(handle);
    glfwSwapInterval(0);  // the loop sets vsync for one window only

    if (first && gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)) == 0) {
        glfwDestroyWindow(handle);
        error = with_glfw_error("cannot load the OpenGL functions");
        return nullptr;
    }

    auto window = std::make_unique<Window>();
    window->handle = handle;
    window->info = info;
    window->owned = std::move(owned);
    if (window->owned != nullptr) {
        window->info.editor = window->owned.get();
    }
    EditorBackend* editor = window->info.editor;
    window->bar = ControlBar([editor]() { return editor->begin_gesture(); });

    IMGUI_CHECKVERSION();
    window->imgui = ImGui::CreateContext();
    ImGui::SetCurrentContext(window->imgui);
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(handle, false);
    ImGui_ImplOpenGL3_Init("#version 330");

    glfwSetWindowUserPointer(handle, window.get());
    glfwSetWindowFocusCallback(handle, on_focus);
    glfwSetCursorEnterCallback(handle, on_cursor_enter);
    glfwSetCursorPosCallback(handle, on_cursor_pos);
    glfwSetMouseButtonCallback(handle, on_mouse_button);
    glfwSetScrollCallback(handle, on_scroll);
    glfwSetKeyCallback(handle, on_key);
    glfwSetCharCallback(handle, on_char);

    window->renderer = std::make_unique<Renderer>();
    if (!window->renderer->ok()) {
        error = "cannot set up drawing: " + window->renderer->error();
        destroy_window(*window);
        return nullptr;
    }

    rebuild(*window);
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(handle, &width, &height);
    window->camera = geom::Camera::fitted(*window->bounds, aspect_of(width, height));
    return window;
}

// Only the first window waits for the display's vertical refresh, so that the
// frame rate does not divide by the number of windows. When it closes, the next
// one takes over.
void apply_vsync(std::vector<std::unique_ptr<Window>>& windows) {
    for (std::size_t i = 0; i < windows.size(); ++i) {
        Window& window = *windows[i];
        const bool wanted = i == 0;
        if (window.vsync != wanted) {
            glfwMakeContextCurrent(window.handle);
            glfwSwapInterval(wanted ? 1 : 0);
            window.vsync = wanted;
        }
    }
}

// Closing a window while there are unsaved changes asks first, once per window,
// like 'quit' in edit. The changes belong to all the windows, so the question is
// asked also when other windows remain; the text says that they would still hold
// the changes.
bool may_close(Window& window, std::size_t open_windows) {
    if (window.info.editor->has_unsaved_changes() && !window.close_warned) {
        const std::string text =
            open_windows > 1
                ? "You have unsaved changes. The other windows still hold them. Type 'save' to "
                  "keep them, or close this window again."
                : "You have unsaved changes. Type 'save' to keep them, or close the window "
                  "again to leave without saving.";
        window.console.add_text(LineKind::Note, text);
        window.close_warned = true;
        return false;
    }
    return true;
}

// One frame of one window: input, drawing, and the commands typed in it.
void run_frame(Window& window, std::size_t open_windows, bool& quit_all,
               std::vector<PendingOpen>& pending) {
    glfwMakeContextCurrent(window.handle);
    ImGui::SetCurrentContext(window.imgui);
    EditorBackend& editor = *window.info.editor;
    Console& console = window.console;

    if (glfwWindowShouldClose(window.handle) == GLFW_TRUE) {
        glfwSetWindowShouldClose(window.handle, GLFW_FALSE);
        if (may_close(window, open_windows)) {
            window.closing = true;
            return;
        }
    }

    // Another window may have changed what this one shows.
    if (editor.content_version() != window.version) {
        rebuild(window);
    }

    // The bar follows the edits, undo and redo of every window, and 'edit'.
    const std::uint64_t bar_version = editor.bar_version();
    if (bar_version != window.bar_version) {
        window.bar.update(editor.bar());
        window.bar_version = bar_version;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGuiIO& io = ImGui::GetIO();

    // A letter or digit typed while no text field has the keyboard opens the
    // command field, or, if it is open but lost the keyboard (after a click
    // elsewhere), gives it back. The character and the ones typed with it are
    // added at the end of what is in the field. `field_open` is passed as false
    // on purpose: an open field that has lost the keyboard takes typing back.
    // Typing in a field of the bar is not a command.
    if (!window.bar_active && (!console.field_open() || !io.WantTextInput)) {
        const bool modifier = io.KeyCtrl || io.KeyAlt || io.KeySuper;
        bool taken = false;
        for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
            const unsigned int character = static_cast<unsigned int>(io.InputQueueCharacters[i]);
            if (!taken) {
                if (opens_field(character, false, io.WantTextInput, modifier)) {
                    taken = true;
                    if (!console.field_open()) {
                        console.open_field();
                        window.buffer.fill('\0');
                    }
                    append_to(window.buffer, static_cast<char>(character));
                }
            } else if (character >= 32 && character < 127) {
                append_to(window.buffer, static_cast<char>(character));
            }
        }
        if (taken) {
            window.focus_field = true;
            window.cursor_to_end = true;
            io.InputQueueCharacters.resize(0);
        }
    }

    // Escape in a field of the bar only gives up that edit.
    const bool escape_down = glfwGetKey(window.handle, GLFW_KEY_ESCAPE) == GLFW_PRESS;
    if (escape_down && !window.escape_was_down && !window.bar_active) {
        switch (console.press_escape()) {
            case Console::EscapeAction::ClosedField:
                window.buffer.fill('\0');
                break;
            case Console::EscapeAction::ClosedOverlay:
                break;
            case Console::EscapeAction::CloseWindow:
                if (may_close(window, open_windows)) {
                    window.closing = true;
                }
                break;
        }
    }
    window.escape_was_down = escape_down;

    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(window.handle, &width, &height);
    const double aspect = aspect_of(width, height);
    control_camera(*window.camera, *window.bounds, aspect);

    draw_info(window.info, window.update, editor.has_unsaved_changes());
    window.bar_active = draw_bar(window);
    draw_output(console);
    const std::optional<std::string> entered =
        draw_field(console, window.buffer, window.focus_field, window.cursor_to_end);

    if (entered.has_value() && !is_blank(*entered)) {
        console.add_text(LineKind::Command, "> " + *entered);
        console.remember(*entered);
        window.close_warned = false;

        const CommandReply reply = editor.submit(*entered);
        console.add_lines(reply.lines);
        if (reply.model_changed) {
            rebuild(window);
        }
        if (!reply.open_window.empty()) {
            pending.push_back({&window, reply.open_window});
        }
        if (reply.quit) {
            quit_all = true;
            window.closing = true;
        }
    }
    ImGui::Render();

    glViewport(0, 0, width, height);
    glClearColor(0.12f, 0.13f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    window.renderer->draw(window.camera->view(aspect));
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glfwSwapBuffers(window.handle);
}

}  // namespace

ViewerResult run_viewer(const ViewerInfo& info) {
    if (info.editor == nullptr) {
        return ViewerResult{false, "there is no model to show"};
    }

    g_glfw_error.clear();
    glfwSetErrorCallback(remember_glfw_error);
    if (glfwInit() == GLFW_FALSE) {
        return ViewerResult{false,
                            with_glfw_error("cannot start the window system (is a display available?)")};
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);  // required on macOS

    std::vector<std::unique_ptr<Window>> windows;
    {
        std::string error;
        std::unique_ptr<Window> first = create_window(info, nullptr, true, error);
        if (first == nullptr) {
            glfwTerminate();
            return ViewerResult{false, error};
        }
        windows.push_back(std::move(first));
    }

    bool quit_all = false;
    while (!windows.empty() && !quit_all) {
        glfwPollEvents();
        apply_vsync(windows);

        const std::size_t open_windows = static_cast<std::size_t>(
            std::count_if(windows.begin(), windows.end(),
                          [](const std::unique_ptr<Window>& window) { return !window->closing; }));
        std::vector<PendingOpen> pending;
        for (const std::unique_ptr<Window>& window : windows) {
            if (!window->closing) {
                run_frame(*window, open_windows, quit_all, pending);
            }
        }

        // Windows are added only now, so that the list was not changed while it
        // was being walked.
        for (const PendingOpen& request : pending) {
            if (quit_all) {
                break;
            }
            NewWindow requested = request.from->info.editor->open_window(request.what);
            if (requested.editor == nullptr) {
                request.from->console.add_text(LineKind::Error, requested.error);
                continue;
            }
            ViewerInfo created_info;
            created_info.title = requested.title;
            created_info.file = requested.file;
            std::string error;
            std::unique_ptr<Window> created =
                create_window(created_info, std::move(requested.editor), false, error);
            if (created == nullptr) {
                request.from->console.add_text(LineKind::Error, error);
                continue;
            }
            windows.push_back(std::move(created));
        }

        for (const std::unique_ptr<Window>& window : windows) {
            if (window->closing) {
                destroy_window(*window);
            }
        }
        windows.erase(std::remove_if(windows.begin(), windows.end(),
                                     [](const std::unique_ptr<Window>& window) {
                                         return window->closing;
                                     }),
                      windows.end());
    }

    for (const std::unique_ptr<Window>& window : windows) {
        destroy_window(*window);
    }
    windows.clear();
    glfwTerminate();
    return ViewerResult{};
}

}  // namespace ultrasimple::ui
