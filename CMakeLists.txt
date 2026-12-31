cmake_minimum_required(VERSION 3.21)
project(UltraSimple VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ULTRASIMPLE_BUILD_UI "Build the graphical user interface" ON)
option(ULTRASIMPLE_BUILD_TESTS "Build unit tests" ON)

find_package(glm CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(ultrasimple_expr
    src/expr/ast.cpp
    src/expr/evaluator.cpp
    src/expr/lexer.cpp
    src/expr/parser.cpp
)
target_include_directories(ultrasimple_expr PUBLIC src)
target_link_libraries(ultrasimple_expr PUBLIC glm::glm nlohmann_json::nlohmann_json)

add_library(ultrasimple_core
    src/core/dependency_graph.cpp
    src/core/document.cpp
    src/core/document_restore.cpp
    src/core/evaluator.cpp
    src/core/evaluator_chain.cpp
    src/core/expression_text.cpp
    src/core/parameter.cpp
    src/core/pure_expression.cpp
    src/core/reference.cpp
    src/core/shape.cpp
    src/core/uuid.cpp
    src/core/version.cpp
)
target_link_libraries(ultrasimple_core PUBLIC ultrasimple_expr)

add_library(ultrasimple_io
    src/io/file_data.cpp
    src/io/file_util.cpp
    src/io/json_format.cpp
    src/io/snapshot.cpp
)
target_link_libraries(ultrasimple_io PUBLIC ultrasimple_core nlohmann_json::nlohmann_json)

# Geometry. It loads the files of submodel instances, so it needs ultrasimple_io.
add_library(ultrasimple_geom
    src/geom/camera.cpp
    src/geom/guides.cpp
    src/geom/math.cpp
    src/geom/mesh.cpp
    src/geom/scene.cpp
    src/geom/scene_bounds.cpp
    src/geom/transform.cpp
    src/geom/view.cpp
)
target_link_libraries(ultrasimple_geom PUBLIC ultrasimple_core ultrasimple_io)

# What the window decides without OpenGL (command field, output, history, the
# editing bar), so it can be tested.
add_library(ultrasimple_console
    src/ui/console.cpp
    src/ui/control_bar.cpp
)
target_include_directories(ultrasimple_console PUBLIC src)

add_library(ultrasimple_cmd
    src/cmd/attribute_text.cpp
    src/cmd/command_parser.cpp
    src/cmd/name_generator.cpp
    src/cmd/submodel_path.cpp
)
target_include_directories(ultrasimple_cmd PUBLIC src)

add_library(ultrasimple_session
    src/cmd/appearance.cpp
    src/cmd/config.cpp
    src/cmd/edit_support.cpp
    src/cmd/file_child_source.cpp
    src/cmd/session.cpp
    src/cmd/session_active.cpp
    src/cmd/session_attributes.cpp
    src/cmd/session_controls.cpp
    src/cmd/session_gesture.cpp
    src/cmd/session_open.cpp
    src/cmd/session_overrides.cpp
    src/cmd/session_set.cpp
    src/cmd/session_submodels.cpp
    src/cmd/submodel_check.cpp
    src/cmd/workspace.cpp
)
target_link_libraries(ultrasimple_session PUBLIC ultrasimple_cmd ultrasimple_io nlohmann_json::nlohmann_json)

add_library(ultrasimple_app
    src/app/cli.cpp
    src/app/edit_shell.cpp
    src/app/shell.cpp
)
target_link_libraries(ultrasimple_app PUBLIC ultrasimple_io ultrasimple_session)

# The window. Built unless -DULTRASIMPLE_BUILD_UI=OFF is given; the headless
# libraries and tests do not depend on it, except that 'view' in
# ultrasimple_app calls it.
if(ULTRASIMPLE_BUILD_UI)
    find_package(glfw3 CONFIG REQUIRED)
    find_package(glad CONFIG REQUIRED)
    find_package(imgui CONFIG REQUIRED)
    add_library(ultrasimple_ui
        src/ui/renderer.cpp
        src/ui/viewer.cpp
    )
    target_include_directories(ultrasimple_ui PUBLIC src)
    target_link_libraries(ultrasimple_ui PUBLIC ultrasimple_geom ultrasimple_console glfw glad::glad imgui::imgui)
    target_link_libraries(ultrasimple_app PUBLIC ultrasimple_ui)
    target_sources(ultrasimple_app PRIVATE src/app/session_editor.cpp)
    target_compile_definitions(ultrasimple_app PRIVATE ULTRASIMPLE_WITH_UI=1)
endif()

add_executable(ultrasimple src/main.cpp)
target_link_libraries(ultrasimple PRIVATE ultrasimple_app)

if(ULTRASIMPLE_BUILD_TESTS)
    enable_testing()
    add_executable(ultrasimple_tests
        tests/test_main.cpp
        tests/active_model_guard_tests.cpp
        tests/active_model_scene_tests.cpp
        tests/active_model_tests.cpp
        tests/appearance_tests.cpp
        tests/attribute_tests.cpp
        tests/expr_tests.cpp
        tests/dependency_tests.cpp
        tests/cli_tests.cpp
        tests/command_parser_tests.cpp
        tests/config_tests.cpp
        tests/console_tests.cpp
        tests/control_bar_derived_tests.cpp
        tests/control_bar_tests.cpp
        tests/controls_storage_tests.cpp
        tests/document_tests.cpp
        tests/edit_command_parser_tests.cpp
        tests/edit_shell_tests.cpp
        tests/evaluator_tests.cpp
        tests/expression_text_tests.cpp
        tests/file_util_tests.cpp
        tests/geom_camera_tests.cpp
        tests/geom_guides_tests.cpp
        tests/geom_math_tests.cpp
        tests/geom_mesh_tests.cpp
        tests/geom_override_scene_tests.cpp
        tests/geom_scene_bounds_tests.cpp
        tests/geom_scene_tests.cpp
        tests/geom_submodel_scene_tests.cpp
        tests/geom_transform_tests.cpp
        tests/geom_view_tests.cpp
        tests/gesture_tests.cpp
        tests/identity_save_tests.cpp
        tests/json_tests.cpp
        tests/multi_window_tests.cpp
        tests/name_generator_tests.cpp
        tests/nested_evaluator_tests.cpp
        tests/nested_scene_tests.cpp
        tests/nested_session_tests.cpp
        tests/open_command_tests.cpp
        tests/override_command_parser_tests.cpp
        tests/override_command_script_tests.cpp
        tests/override_command_tests.cpp
        tests/override_evaluator_tests.cpp
        tests/override_storage_tests.cpp
        tests/persistence_flow_tests.cpp
        tests/pin_command_parser_tests.cpp
        tests/pin_command_tests.cpp
        tests/reference_helper_tests.cpp
        tests/reference_integration_tests.cpp
        tests/reference_tests.cpp
        tests/restore_tests.cpp
        tests/session_tests.cpp
        tests/set_in_submodel_script_tests.cpp
        tests/set_in_submodel_tests.cpp
        tests/shell_tests.cpp
        tests/snapshot_tests.cpp
        tests/submodel_tests.cpp
        tests/transform_tests.cpp
        tests/unresolved_submodel_tests.cpp
        tests/uuid_reference_tests.cpp
        tests/workspace_tests.cpp
    )
    # The editor that connects the window to a session exists only with the UI.
    if(ULTRASIMPLE_BUILD_UI)
        target_sources(ultrasimple_tests PRIVATE
            tests/session_editor_tests.cpp
            tests/session_editor_bar_tests.cpp)
    endif()
    target_link_libraries(ultrasimple_tests PRIVATE ultrasimple_app ultrasimple_geom ultrasimple_console)
    target_include_directories(ultrasimple_tests PRIVATE tests)
    add_test(NAME ultrasimple_tests COMMAND ultrasimple_tests)
endif()
