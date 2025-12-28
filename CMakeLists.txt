cmake_minimum_required(VERSION 3.21)
project(ARch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenCV REQUIRED)
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)

add_executable(ARch
    src/main.cpp
    src/render/Shader.cpp
    src/render/Primitives.h
)

target_link_libraries(ARch
    ${OpenCV_LIBS}
    OpenGL::GL
    glfw
    glm::glm
    imgui::imgui
    glad::glad
)
