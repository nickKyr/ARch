cmake_minimum_required(VERSION 3.21)
project(ARch VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# OpenCV from vcpkg (vcpkg.json); ArUco is part of the main objdetect module.
find_package(OpenCV CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(Threads REQUIRED)

message(STATUS "OpenCV ${OpenCV_VERSION} from ${OpenCV_DIR}")

# ---------------- Analysis builds (presets asan, tsan, tidy) ----------------
# Must come before the targets: add_compile_options and CMAKE_CXX_CLANG_TIDY apply to targets
# created after them. They affect ARch's own code only, not the vcpkg libraries.

# Sanitizers: "address;undefined" or "thread" (ThreadSanitizer cannot be combined with AddressSanitizer)
set(ARCH_SANITIZERS "" CACHE STRING "Sanitizers to build with: address;undefined or thread")
if(ARCH_SANITIZERS)
    if("thread" IN_LIST ARCH_SANITIZERS AND "address" IN_LIST ARCH_SANITIZERS)
        message(FATAL_ERROR "ARCH_SANITIZERS: thread and address cannot be used together")
    endif()
    list(JOIN ARCH_SANITIZERS "," ARCH_SANITIZER_LIST)
    message(STATUS "Sanitizers: ${ARCH_SANITIZER_LIST}")
    # -fno-sanitize-recover: the first finding stops the program, so tests and CI fail on it
    add_compile_options(-fsanitize=${ARCH_SANITIZER_LIST} -fno-sanitize-recover=all -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${ARCH_SANITIZER_LIST})
endif()

# clang-tidy on every compiled file of the app (checks in .clang-tidy; any finding fails the build)
option(ARCH_CLANG_TIDY "Run clang-tidy while compiling" OFF)
if(ARCH_CLANG_TIDY)
    find_program(ARCH_CLANG_TIDY_EXE NAMES clang-tidy clang-tidy-18
                 HINTS /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin REQUIRED)
    message(STATUS "clang-tidy: ${ARCH_CLANG_TIDY_EXE}")
    set(CMAKE_CXX_CLANG_TIDY ${ARCH_CLANG_TIDY_EXE})
endif()

# Pure math with no camera or GL dependency, shared by the app and the tests
add_library(arch_math STATIC
    src/vision/Pose.cpp
    src/vision/CameraCalibration.cpp
    src/vision/PoseFilter.cpp
)
target_include_directories(arch_math PUBLIC src)
target_link_libraries(arch_math PUBLIC ${OpenCV_LIBS} glm::glm)

# Command line and file locations: no camera or window either, so the tests use them too
add_library(arch_app STATIC
    src/app/CommandLine.cpp
    src/app/Paths.cpp
)
# glad: AppConfig.h includes DepthEstimator.h, which includes the GL header
target_link_libraries(arch_app PUBLIC arch_math glad::glad)
# # Per-machine data (camera calibration) lives in the repo but outside build/, so `rm -rf build` keeps it
# target_compile_definitions(arch_app PRIVATE ARCH_CALIBRATION_DIR="${CMAKE_SOURCE_DIR}/calibration")

add_executable(ARch
    src/main.cpp
    src/app/Application.cpp
    src/vision/Camera.cpp
    src/vision/CalibrationTool.cpp
    src/vision/DepthEstimator.cpp
    src/vision/LightingEstimator.cpp
    src/render/CubeMesh.cpp
    src/render/FullscreenQuad.cpp
    src/render/Mesh.cpp
    src/render/Renderer.cpp
    src/render/Shader.cpp
    src/render/Texture2D.cpp
    src/render/VirtualObject.cpp
    src/render/Window.cpp
    src/scene/Scene.cpp
)

target_include_directories(ARch PRIVATE src)

target_compile_options(ARch PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>)

# # Per-machine data (camera calibration) lives in the repo but outside build/, so `rm -rf build` keeps it
# target_compile_definitions(ARch PRIVATE ARCH_CALIBRATION_DIR="${CMAKE_SOURCE_DIR}/calibration")

target_link_libraries(ARch PRIVATE
    arch_app
    OpenGL::GL
    glfw
    glm::glm
    glad::glad
    Threads::Threads
)

# Shaders are loaded from <executable dir>/shaders.
# Copied on every build so shader edits are picked up without relinking.
add_custom_target(copy_shaders ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets/shaders ${CMAKE_BINARY_DIR}/shaders
    COMMENT "Copying shaders next to the executable")
add_dependencies(ARch copy_shaders)

# Optional depth model for occlusion (not in git: ~60-80 MB). See README, "Occlusion".
if(EXISTS ${CMAKE_SOURCE_DIR}/assets/models)
    add_custom_target(copy_models ALL
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                ${CMAKE_SOURCE_DIR}/assets/models ${CMAKE_BINARY_DIR}/models
        COMMENT "Copying models next to the executable")
    add_dependencies(ARch copy_models)
endif()

# Release bundle layout: <prefix>/ARch, <prefix>/shaders/, <prefix>/markers/
install(TARGETS ARch RUNTIME DESTINATION .)
install(DIRECTORY assets/models DESTINATION . OPTIONAL)
install(DIRECTORY assets/shaders DESTINATION .)
install(DIRECTORY assets/markers DESTINATION . OPTIONAL)

include(CTest)
if(BUILD_TESTING)
    find_package(Catch2 3 CONFIG REQUIRED)
    add_executable(arch_tests
        tests/test_pose.cpp
        tests/test_projection.cpp
        tests/test_calibration.cpp
        tests/test_pose_filter.cpp
        tests/test_command_line.cpp
    )
    target_link_libraries(arch_tests PRIVATE arch_app Catch2::Catch2WithMain)
    # Catch2's assertion macros trip several clang-tidy checks; tidy checks the app, not the tests
    set_target_properties(arch_tests PROPERTIES CXX_CLANG_TIDY "")
    include(Catch)
    catch_discover_tests(arch_tests)
endif()
