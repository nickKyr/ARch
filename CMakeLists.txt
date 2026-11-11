cmake_minimum_required(VERSION 3.21)
project(ARch VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# OpenCV 4.7+ (ArUco detection is part of the main objdetect module).
# For a non-default install, configure with -DOpenCV_DIR=<prefix>/lib/cmake/opencv4.
find_package(OpenCV REQUIRED)
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)

message(STATUS "OpenCV ${OpenCV_VERSION} from ${OpenCV_DIR}")

add_executable(ARch
    src/main.cpp
    src/vision/Camera.cpp
    src/vision/DepthEstimator.cpp
    src/vision/LightingEstimator.cpp
    src/vision/Pose.cpp
    src/render/CubeMesh.cpp
    src/render/FullscreenQuad.cpp
    src/render/Mesh.cpp
    src/render/Renderer.cpp
    src/render/Shader.cpp
    src/render/Texture2D.cpp
    src/render/VirtualObject.cpp
    src/scene/Scene.cpp
)

target_include_directories(ARch PRIVATE src)

target_compile_options(ARch PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

target_link_libraries(ARch PRIVATE
    ${OpenCV_LIBS}
    OpenGL::GL
    glfw
    glm::glm
    glad::glad
)

# Shaders are loaded from <executable dir>/shaders.
# Copied on every build so shader edits are picked up without relinking.
add_custom_target(copy_shaders ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets/shaders ${CMAKE_BINARY_DIR}/shaders
    COMMENT "Copying shaders next to the executable")
add_dependencies(ARch copy_shaders)

# Release bundle layout: <prefix>/ARch, <prefix>/shaders/, <prefix>/markers/
install(TARGETS ARch RUNTIME DESTINATION .)
install(DIRECTORY assets/shaders DESTINATION .)
install(DIRECTORY assets/markers DESTINATION . OPTIONAL)