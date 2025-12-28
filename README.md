**A**ugmented **R**eality Ar**ch**itecture Software (C++ / OpenGL / OpenCV)

## Overview
A real-time augmented reality system for placing virtual furniture
into real-world environments using camera pose estimation and
physically plausible rendering.

## Features
- Camera calibration & pose tracking
- Plane detection and anchoring
- Real-scale furniture placement
- Occlusion handling
- Lighting estimation
- Modern OpenGL renderer

## Technologies
- C++20
- OpenCV
- OpenGL 4.5 (project 3D furniture into the camera image)
- GLFW
- GLM
- ImGui
- CMake

## Install prerequisites:
```
brew install cmake ninja pkg-config
```

Install vcpkg:
```
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
./bootstrap-vcpkg.sh
```
Install required libraries:
```
./vcpkg install opencv
./vcpkg install glfw3
./vcpkg install glm
./vcpkg install imgui
./vcpkg install glad
```
Build **ARch**:
```
cmake --preset vcpkg
cmake --build build
```
For clean build, before build command, do:
```
rm -rf build
```
Run the executable:
```
./build/ARch
```