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

### Install with vcpkg 
Install most of the libraries via vcpkg
```
./vcpkg install glfw3
./vcpkg install glm
./vcpkg install imgui
./vcpkg install glad
```

### Build OpenCV from source
Build OpenCV from source to have ArUco (part of opencv_contrib);
opencv_contrib is not included if installing opencv via vcpkg.

Clone both repos:
```
git clone https://github.com/opencv/opencv.git
git clone https://github.com/opencv/opencv_contrib.git
cd opencv
mkdir build && cd build
```
Run CMake pointing modules path:
```
cmake -D CMAKE_BUILD_TYPE=Release \
      -D OPENCV_EXTRA_MODULES_PATH=../../opencv_contrib/modules \
      -D BUILD_EXAMPLES=OFF \
      -D BUILD_TESTS=OFF \
      -D BUILD_DOCS=OFF \
      -D BUILD_opencv_world=ON \
      -D CMAKE_INSTALL_PREFIX=/usr/local \
      ..
```
Build and install:
```
make -j$(sysctl -n hw.ncpu)
sudo make install
```

## Build the ARch project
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

To synchronize the basic functionality with the public repo:
- Do once; connect public dir of current repo with arch_public repo: 
```
git remote add public git@gitlab.com:NikolausK/arch_public.git
```
- Manually update the files needed inside the public dir
- Synchronize between ARch/pubic and ARch_public repos:
The second public is the nickname of arch_public
```
git subtree push --prefix=public public main
```
