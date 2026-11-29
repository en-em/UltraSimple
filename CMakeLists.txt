cmake_minimum_required(VERSION 3.21)
project(UltraSimple VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ULTRASIMPLE_BUILD_UI "Build the graphical user interface" OFF)

find_package(glm CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

add_library(ultrasimple_core
    src/core/version.cpp
)
target_include_directories(ultrasimple_core PUBLIC src)
target_link_libraries(ultrasimple_core PUBLIC glm::glm nlohmann_json::nlohmann_json)

add_executable(ultrasimple src/main.cpp)
target_link_libraries(ultrasimple PRIVATE ultrasimple_core)

if(ULTRASIMPLE_BUILD_UI)
    find_package(glfw3 CONFIG REQUIRED)
    find_package(imgui CONFIG REQUIRED)
    target_link_libraries(ultrasimple PRIVATE glfw imgui::imgui)
    target_compile_definitions(ultrasimple PRIVATE ULTRASIMPLE_WITH_UI=1)
endif()
