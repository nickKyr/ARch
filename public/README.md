**A**ugmented **R**eality Ar**ch**itecture Software
A C++ augmented reality application that overlays 3D virtual objects onto a live camera feed, anchored to physical ArUco markers using OpenCV pose estimation and OpenGL rendering.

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

## Tech Stack

| Layer | Technology |
|---|---|
| Computer Vision | OpenCV 4 (ArUco, camera calibration) |
| 3D Rendering | OpenGL 4.1 (Core Profile), GLAD, GLFW |
| Math | GLM (matrices, transforms) |
| Language | C++17 |

## Architecture Overview

```
└── src/
    ├── main.cpp
    ├── vision/
    │   └── Camera          — Captures frames, detects ArUco markers, computes pose
    ├── scene/
    │   └── Scene.h         — Holds a list of VirtualObjects
    └── render/
        ├── VirtualObject   — A mesh + transform anchored to a marker
        ├── Renderer        — Orchestrates draw calls (background + 3D objects)
        ├── Shader          — Compiles/links GLSL programs, sets uniforms
        ├── Texture2D       — Uploads OpenCV frames to GPU
        ├── FullscreenQuad  — Renders the camera feed as a background
        └── CubeMesh        — Example 3D geometry (VAO/VBO)
```

## How It Works

### 1. Camera & Pose Estimation (`Camera.cpp`)
Each frame, the camera:
- Captures a BGR frame from the webcam and converts it to RGB (flipped vertically for OpenGL convention).
- Runs ArUco marker detection (`DICT_6X6_250`) via `cv::aruco::detectMarkers`.
- Estimates the marker's 6-DoF pose with `estimatePoseSingleMarkers` using the calibration intrinsics (`CameraCalibration`).
- Converts the OpenCV rotation vector + translation into a `glm::mat4` marker-to-camera transform.
- Applies a coordinate system flip (`scale(1, -1, -1)`) to convert from OpenCV (Y-down, Z-forward) to OpenGL (Y-up, Z-backward).
- Exposes:
  - `getViewMatrix()` — camera's view matrix (inverse of marker-to-camera, in world space)
  - `getMarkerTransform()` — marker's world transform, used to anchor virtual objects

### 2. Scene Graph (`Scene`, `VirtualObject`)
- `Scene` owns a flat list of `shared_ptr<VirtualObject>`.
- Each `VirtualObject` holds:
  - A `local_` transform (object's pose relative to the marker — e.g., 5 cm above, scaled to 5 cm)
  - A `markerToWorld_` transform (updated every frame from the detected marker)
- The final model matrix is: `markerToWorld_ * local_` *(note: currently the `draw()` method uses a separate position/rotation/scale path — see Known Issues below)*.

### 3. Rendering (`Renderer`, `Shader`, `Texture2D`)
Each frame:
1. **Background pass** — depth test disabled; the camera frame is uploaded to a `Texture2D` and drawn on a `FullscreenQuad` using a passthrough shader.
2. **3D pass** — depth test re-enabled; each `VirtualObject::draw()` uploads `model`, `view`, `projection` uniforms and calls the mesh's `glDrawArrays`.

The projection matrix is currently a simple `glm::perspective` (60° FoV). A commented-out path using `buildProjectionFromIntrinsics` exists for a calibration-accurate projection.

### 4. Coordinate Systems
```
OpenCV marker space  →  (scale Y,Z by -1)  →  OpenGL camera space
                                               ↓ glm::inverse()
                                           World / View matrix
```

## Key Files at a Glance

| File | Responsibility |
|---|---|
| `main.cpp` | App loop: grab → upload → detect → draw |
| `Camera.cpp/.h` | Frame capture + ArUco pose pipeline |
| `CameraCalibration.h` | Intrinsics (fx, fy, cx, cy) + distortion coeffs |
| `VirtualObject.cpp/.h` | Per-object transform + draw |
| `Scene.cpp/.h` | Object container |
| `Renderer.cpp/.h` | Background + 3D draw orchestration |
| `CubeMesh.cpp/.h` | Test geometry |
| `Shader.cpp/.h` | GLSL compile/link + uniform setters |
| `Texture2D.cpp/.h` | OpenCV → OpenGL texture upload |
| `FullscreenQuad.cpp/.h` | Background quad geometry |
| `Pose.h` | `Pose` and `MarkerPose` structs |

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

## Synchronize main with the public repo
- Do once; connect public dir of current repo with arch_public repo: 
```
git remote add public git@gitlab.com:NikolausK/arch_public.git
```
- Manually update the files needed inside the public dir of the private repo (cp from private dir).
- Git add & commit for the public file (it will be sent only to the public repo)
- Push the subtree to the public repo:
The second public is the nickname of arch_public
```
git subtree push --prefix=public public main
```
- If you have pushed something to the public repo,
  then split subtree into a branch:
```
git subtree split --prefix=public -b public-branch
```
and then force push that branch:
```
git push public public-branch:main --force
```
Click unprotect main branch in Settings->Repository->Protected Branches

## Quick start orientation

### Marker Setup
Print an ArUco marker from `DICT_6X6_250` at **exactly 10 cm × 10 cm** (or update `markerLength` in `Camera.cpp`).

### Shaders
Place your GLSL shaders at:
```
aux/shaders/background.vert / .frag
aux/shaders/model.vert / .frag
```
The model shader expects uniforms: `model`, `view`, `projection`, `lightDir`, `objectColor`.

### Code Overview

1. Start in `main.cpp` — the loop is: grab frame → detect markers → update scene → render.
2. Marker pose lives in `Camera::computePoseFromMarkers()` — that's where the CV↔GL math happens.
3. To add a new object, create a `Mesh` subclass, wrap it in a `VirtualObject`, set its `localTransform`, and add it to the `Scene`.
4. To fix AR anchoring, update `VirtualObject::draw()` to use `markerToWorld_ * local_` as the model matrix.