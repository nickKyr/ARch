# ARch: Augmented Reality Architecture

A real-time augmented reality application in C++. It tracks a printed ArUco marker with OpenCV, recovers the camera pose, and renders 3D objects anchored to the marker on top of the live camera image with OpenGL.

## Features

- **Marker tracking and 6-DoF pose**: ArUco detection (`DICT_6X6_250`) and pose estimation from camera intrinsics
- **Registered rendering**: the OpenGL projection is built from the same intrinsics used to solve the pose, so virtual objects stay aligned with the marker
- **OpenGL 4.1 core renderer**: camera image as background, lit 3D objects on top
- **Occlusion (heuristic)**: a depth map estimated from the RGB image lets real objects hide virtual ones
- **Lighting estimation (heuristic)**: brightness, ambient colour and light direction are estimated from the frame and smoothed over time
- **Debug mode**: depth, occlusion and marker overlays in separate windows

## Tech stack

| Area | Technology |
|---|---|
| Language | C++20 |
| Computer vision | OpenCV 4.7+ with the contrib `aruco` module |
| Rendering | OpenGL 4.1 core profile, GLFW, GLAD |
| Math | GLM |
| Build | CMake 3.21+, Ninja, vcpkg |

## How it works

Each frame goes through four stages:

1. **Capture and track** (`Camera`): grab a frame, detect the marker, estimate its pose, and build the view matrix.
2. **Analyse** (`DepthEstimator`, `LightingEstimator`): estimate a depth map and the scene lighting from the same frame.
3. **Draw the background** (`Renderer`): upload the frame to a texture and draw it on a fullscreen quad with depth testing off.
4. **Draw the virtual objects** (`Renderer`, `VirtualObject`): the fragment shader lights each object and discards fragments that the depth map says are behind something real.

### Coordinate conventions

- **World frame** is the marker: origin at the marker centre, **+Y along the marker normal**, units in metres.
- **View matrix** maps world to the OpenGL camera (Y up, looking down -Z). It is built from the OpenCV marker pose (Y down, Z forward) with an axis flip.
- **Images stay in OpenCV orientation on the CPU** (row 0 at the top). The vertical flip for OpenGL happens only in the shaders, when a texture is sampled.

## Project structure

```
ARch/
├── CMakeLists.txt
├── CMakePresets.json
├── assets/
│   ├── shaders/            GLSL: background.*, model_occlusion.*
│   └── markers/            printable ArUco marker
├── debug/                  debug visualisations used by --debug
└── src/
    ├── main.cpp            settings (AppConfig) and the frame loop
    ├── vision/
    │   ├── Camera              capture, marker detection, pose, view matrix
    │   ├── CameraCalibration   intrinsics and the matching OpenGL projection
    │   ├── DepthEstimator      heuristic depth map (CPU + R32F texture)
    │   ├── LightingEstimator   smoothed lighting estimate
    │   └── Pose                MarkerPose struct
    ├── scene/
    │   └── Scene               list of virtual objects
    └── render/
        ├── Renderer            draw order and depth state
        ├── VirtualObject       mesh + transform relative to the marker
        ├── Shader              GLSL compile/link with error reporting, uniforms
        ├── Texture2D           camera frame texture
        ├── FullscreenQuad      background geometry
        └── Mesh, CubeMesh      geometry
```

## Build

Developed and tested on macOS (Apple Silicon).

### 1. Tools

```
brew install cmake ninja pkg-config
```

### 2. vcpkg and its libraries

```
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg && ./bootstrap-vcpkg.sh
./vcpkg install glfw3 glm glad
```

Tell the build where vcpkg is (add this to `~/.zshrc`):

```
export VCPKG_ROOT=/path/to/vcpkg
```

### 3. OpenCV with the contrib modules

The ArUco pose functions used here live in `opencv_contrib`, so OpenCV is built from source:

```
git clone https://github.com/opencv/opencv.git
git clone https://github.com/opencv/opencv_contrib.git
cd opencv && mkdir build && cd build
cmake -G Ninja -D CMAKE_BUILD_TYPE=Release \
      -D OPENCV_EXTRA_MODULES_PATH=../../opencv_contrib/modules \
      -D BUILD_EXAMPLES=OFF -D BUILD_TESTS=OFF -D BUILD_PERF_TESTS=OFF -D BUILD_DOCS=OFF \
      -D CMAKE_INSTALL_PREFIX=/usr/local \
      ..
ninja && sudo ninja install
```

If OpenCV is installed somewhere else, add `-DOpenCV_DIR=<prefix>/lib/cmake/opencv4` to the configure command below.

### 4. ARch

```
cmake --preset vcpkg
cmake --build build
```

## Run

1. Print `assets/markers/aruco_6x6_250_id0.png` so that the black square measures **5.3 cm**. For another size, change `markerLength` in `AppConfig` (`src/main.cpp`).
2. Start the app and point the camera at the marker:

```
./build/ARch            # normal mode
./build/ARch --debug    # adds depth / occlusion windows and marker outlines
```

`Esc` quits. On first launch macOS asks for camera access.

Shaders are copied from `assets/shaders/` to `build/shaders/` on every build and loaded from the folder next to the executable, so the app can be started from any directory.

### Settings

Tunable values are gathered in `AppConfig` at the top of `src/main.cpp`: camera index, marker size, object size and material, depth method, occlusion threshold, and clip planes.

## Limitations

- **Occlusion and lighting are heuristics.** Depth is guessed from image edges in a single RGB frame, not measured, so occlusion is approximate.
- **Approximate calibration.** The focal length is a fixed placeholder and lens distortion is ignored. Alignment with the marker is consistent, but metric distance is not exact.
- **Single marker.** Only the first detected marker is used as the anchor.
- **One test object.** The scene contains a cube; there is no model loading yet.

## Roadmap

- Load camera calibration from a file
- Pose from `cv::solvePnP`, removing the dependency on `opencv_contrib`
- Learned monocular depth (for example MiDaS) for real occlusion
- Model loading (OBJ / glTF) for furniture placement
- Plane detection for markerless anchoring
- Unit tests for the projection and coordinate conversions

## License

MIT. See [LICENSE](LICENSE).