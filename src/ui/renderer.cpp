#include "ui/renderer.hpp"

#include <glad/glad.h>

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "geom/bounds.hpp"
#include "geom/guides.hpp"
#include "geom/scene_bounds.hpp"
#include "geom/view.hpp"

namespace ultrasimple::ui {
namespace {

constexpr const char* kMeshVertexShader = R"glsl(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
out vec3 world_normal;
void main() {
    world_normal = mat3(model) * normal;
    gl_Position = projection * view * model * vec4(position, 1.0);
}
)glsl";

constexpr const char* kMeshFragmentShader = R"glsl(#version 330 core
in vec3 world_normal;
uniform vec3 color;
out vec4 frag_color;
void main() {
    vec3 normal = normalize(world_normal);
    float diffuse = max(dot(normal, normalize(vec3(0.4, -0.6, 0.7))), 0.0);
    float shade = 0.35 + 0.65 * diffuse;
    frag_color = vec4(color * shade, 1.0);
}
)glsl";

constexpr const char* kLineVertexShader = R"glsl(#version 330 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
uniform mat4 view_projection;
out vec3 line_color;
void main() {
    line_color = color;
    gl_Position = view_projection * vec4(position, 1.0);
}
)glsl";

constexpr const char* kLineFragmentShader = R"glsl(#version 330 core
in vec3 line_color;
out vec4 frag_color;
void main() {
    frag_color = vec4(line_color, 1.0);
}
)glsl";

static_assert(sizeof(geom::Vertex) == 6 * sizeof(float));
static_assert(sizeof(geom::LineVertex) == 6 * sizeof(float));

GLuint compile_shader(GLenum type, const char* source, std::string& error) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_TRUE) {
        return shader;
    }
    char log[1024] = {};
    GLsizei length = 0;
    glGetShaderInfoLog(shader, static_cast<GLsizei>(sizeof(log)), &length, log);
    error = std::string(type == GL_VERTEX_SHADER ? "vertex shader: " : "fragment shader: ") +
            std::string(log, static_cast<std::size_t>(length > 0 ? length : 0));
    glDeleteShader(shader);
    return 0;
}

GLuint link_program(const char* vertex_source, const char* fragment_source, std::string& error) {
    const GLuint vertex = compile_shader(GL_VERTEX_SHADER, vertex_source, error);
    if (vertex == 0) {
        return 0;
    }
    const GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_source, error);
    if (fragment == 0) {
        glDeleteShader(vertex);
        return 0;
    }

    const GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint status = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (status == GL_TRUE) {
        return program;
    }
    char log[1024] = {};
    GLsizei length = 0;
    glGetProgramInfoLog(program, static_cast<GLsizei>(sizeof(log)), &length, log);
    error = "shader program: " +
            std::string(log, static_cast<std::size_t>(length > 0 ? length : 0));
    glDeleteProgram(program);
    return 0;
}

void* buffer_offset(std::size_t bytes) {
    return reinterpret_cast<void*>(bytes);
}

}  // namespace

struct Renderer::Impl {
    struct GpuMesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei index_count = 0;
        std::array<float, 16> model{};
        std::array<float, 3> color{};
    };
    struct GpuLines {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLsizei vertex_count = 0;
    };

    std::string error;
    GLuint mesh_program = 0;
    GLuint line_program = 0;
    GLint model_location = -1;
    GLint view_location = -1;
    GLint projection_location = -1;
    GLint color_location = -1;
    GLint view_projection_location = -1;
    std::vector<GpuMesh> meshes;
    GpuLines grid;
    GpuLines axes;
    geom::Bounds bounds;

    void release_lines(GpuLines& lines) {
        if (lines.vbo != 0) {
            glDeleteBuffers(1, &lines.vbo);
        }
        if (lines.vao != 0) {
            glDeleteVertexArrays(1, &lines.vao);
        }
        lines = GpuLines{};
    }

    void release_scene() {
        for (GpuMesh& mesh : meshes) {
            glDeleteBuffers(1, &mesh.vbo);
            glDeleteBuffers(1, &mesh.ebo);
            glDeleteVertexArrays(1, &mesh.vao);
        }
        meshes.clear();
        release_lines(grid);
        release_lines(axes);
    }

    void upload_lines(GpuLines& lines, const std::vector<geom::LineVertex>& vertices) {
        lines.vertex_count = static_cast<GLsizei>(vertices.size());
        glGenVertexArrays(1, &lines.vao);
        glGenBuffers(1, &lines.vbo);
        glBindVertexArray(lines.vao);
        glBindBuffer(GL_ARRAY_BUFFER, lines.vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(vertices.size() * sizeof(geom::LineVertex)),
                     vertices.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(geom::LineVertex),
                              buffer_offset(offsetof(geom::LineVertex, x)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(geom::LineVertex),
                              buffer_offset(offsetof(geom::LineVertex, r)));
        glBindVertexArray(0);
    }

    ~Impl() {
        release_scene();
        if (mesh_program != 0) {
            glDeleteProgram(mesh_program);
        }
        if (line_program != 0) {
            glDeleteProgram(line_program);
        }
    }
};

Renderer::Renderer() : impl_(std::make_unique<Impl>()) {
    Impl& impl = *impl_;
    impl.mesh_program = link_program(kMeshVertexShader, kMeshFragmentShader, impl.error);
    if (impl.mesh_program == 0) {
        return;
    }
    impl.line_program = link_program(kLineVertexShader, kLineFragmentShader, impl.error);
    if (impl.line_program == 0) {
        return;
    }
    impl.model_location = glGetUniformLocation(impl.mesh_program, "model");
    impl.view_location = glGetUniformLocation(impl.mesh_program, "view");
    impl.projection_location = glGetUniformLocation(impl.mesh_program, "projection");
    impl.color_location = glGetUniformLocation(impl.mesh_program, "color");
    impl.view_projection_location = glGetUniformLocation(impl.line_program, "view_projection");
}

Renderer::~Renderer() = default;

bool Renderer::ok() const noexcept { return impl_->error.empty(); }

const std::string& Renderer::error() const noexcept { return impl_->error; }

void Renderer::set_scene(const geom::Scene& scene) {
    if (!ok()) {
        return;
    }
    Impl& impl = *impl_;
    impl.release_scene();
    impl.bounds = geom::scene_bounds(scene);

    for (const geom::SceneShape& shape : scene.shapes) {
        Impl::GpuMesh gpu;
        gpu.index_count = static_cast<GLsizei>(shape.mesh.indices.size());
        gpu.model = shape.world.to_float();
        gpu.color = shape.color;

        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(shape.mesh.vertices.size() * sizeof(geom::Vertex)),
                     shape.mesh.vertices.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(shape.mesh.indices.size() * sizeof(std::uint32_t)),
                     shape.mesh.indices.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(geom::Vertex),
                              buffer_offset(offsetof(geom::Vertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(geom::Vertex),
                              buffer_offset(offsetof(geom::Vertex, normal)));
        glBindVertexArray(0);
        impl.meshes.push_back(gpu);
    }

    const geom::Guides guides = geom::make_guides(impl.bounds);
    impl.upload_lines(impl.grid, guides.grid);
    impl.upload_lines(impl.axes, guides.axes);
}

void Renderer::draw(int width, int height) {
    if (!ok() || width <= 0 || height <= 0) {
        return;
    }
    Impl& impl = *impl_;

    const geom::View view =
        geom::default_view(impl.bounds, static_cast<double>(width) / static_cast<double>(height));
    const std::array<float, 16> view_matrix = view.view.to_float();
    const std::array<float, 16> projection_matrix = view.projection.to_float();
    const std::array<float, 16> view_projection = (view.projection * view.view).to_float();

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    glUseProgram(impl.mesh_program);
    glUniformMatrix4fv(impl.view_location, 1, GL_FALSE, view_matrix.data());
    glUniformMatrix4fv(impl.projection_location, 1, GL_FALSE, projection_matrix.data());
    for (const Impl::GpuMesh& mesh : impl.meshes) {
        glUniformMatrix4fv(impl.model_location, 1, GL_FALSE, mesh.model.data());
        glUniform3fv(impl.color_location, 1, mesh.color.data());
        glBindVertexArray(mesh.vao);
        glDrawElements(GL_TRIANGLES, mesh.index_count, GL_UNSIGNED_INT, nullptr);
    }

    glDisable(GL_CULL_FACE);
    glUseProgram(impl.line_program);
    glUniformMatrix4fv(impl.view_projection_location, 1, GL_FALSE, view_projection.data());
    if (impl.grid.vao != 0) {
        glBindVertexArray(impl.grid.vao);
        glDrawArrays(GL_LINES, 0, impl.grid.vertex_count);
    }
    if (impl.axes.vao != 0) {
        glBindVertexArray(impl.axes.vao);
        glDrawArrays(GL_LINES, 0, impl.axes.vertex_count);
    }
    glBindVertexArray(0);
    glUseProgram(0);
}

}  // namespace ultrasimple::ui
