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
    src/vision/Camera.cpp
    src/vision/CameraCalibration.h
    src/vision/MarkerTracker.h
    src/vision/Pose.h
    src/render/CameraBackground.h
    src/render/CameraIntrinsics.cpp
    src/render/CubeMesh.cpp
    src/render/FullscreenQuad.cpp
    src/render/Mesh.cpp
    src/render/Renderer.cpp
    src/render/Shader.cpp
    src/render/Texture2D.cpp
)

target_link_libraries(ARch
    ${OpenCV_LIBS}
    OpenGL::GL
    glfw
    glm::glm
    imgui::imgui
    glad::glad
)
