[![GitHub CI](https://github.com/nickKyr/ARch/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/nickKyr/ARch/actions/workflows/ci.yml)
[![GitLab CI](https://gitlab.com/NikolausK/arch/badges/main/pipeline.svg)](https://gitlab.com/NikolausK/arch/-/pipelines)

# ARch: Augmented Reality Architecture

A real-time augmented reality application in C++. It tracks a printed ArUco marker with OpenCV, recovers the camera pose, and renders 3D objects anchored to the marker on top of the live camera image with OpenGL.

## Features

- **Marker tracking and 6-DoF pose**: ArUco detection (`DICT_6X6_250`) with subpixel corners and pose estimation from camera intrinsics, tracked over time: the planar pose ambiguity is resolved from the previous frame, the pose is smoothed (One-Euro filter) and held through short detection dropouts
- **Registered rendering**: the OpenGL projection is built from the same intrinsics used to solve the pose, so virtual objects stay aligned with the marker
- **OpenGL 4.1 core renderer**: camera image as background, lit 3D objects on top
- **Camera calibration**: built-in ChArUco calibration (`--calibrate`); lens distortion is removed from the background
- **Occlusion**: a metric depth map from a learned model (MiDaS, scaled with the marker) lets real objects hide virtual ones; an edge heuristic is the fallback
- **Lighting estimation (heuristic)**: brightness, ambient colour and light direction are estimated from the frame and smoothed over time
- **Debug mode**: depth, occlusion and marker overlays in separate windows

## Tech stack

| Area | Technology |
|---|---|
| Language | C++20 |
| Computer vision | OpenCV 4 via vcpkg (ArUco, solvePnP, calibration, dnn) |
| Rendering | OpenGL 4.1 core profile, GLFW, GLAD |
| Math | GLM |
| Build and tests | CMake 3.21+, Ninja, vcpkg, Catch2 |

## How it works

Each frame goes through four stages:

1. **Capture and track** (`Camera`): grab a frame, detect the marker, estimate its pose, and build the view matrix.
2. **Analyse** (`DepthEstimator`, `LightingEstimator`): estimate a depth map and the scene lighting from the same frame.
3. **Draw the background** (`Renderer`): upload the frame to a texture and draw it with depth testing off, in the largest rectangle of the window with the camera's aspect ratio (black bars instead of stretching).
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
├── vcpkg.json              dependency manifest
├── .clang-tidy             clang-tidy checks (preset tidy)
├── .github/                GitHub Actions workflow (same jobs)
├── ci/                     sanitizer suppressions for CI
├── .vcpkg-cache/           compiled vcpkg packages (not in git)
├── calibration/            your camera calibration, written by --calibrate (not in git)
├── assets/
│   ├── shaders/            GLSL: background.*, model_occlusion.*
│   ├── markers/            printable ArUco marker
│   └── models/             MiDaS depth model (.onnx, not in git)
├── debug/                  debug visualisations used by --debug
├── tests/                  unit tests (Catch2)
└── src/
    ├── main.cpp            reads the command line, runs the chosen action or the app
    ├── app/
    │   ├── AppConfig.h         all tunable settings
    │   ├── CommandLine         argument parsing (no side effects, unit-tested)
    │   ├── Paths               executable folder, asset and calibration locations
    │   └── Application         window, vision and scene; the frame loop
    ├── vision/
    │   ├── CalibrationTool     --calibrate window, printable board and marker
    │   ├── Camera              capture, marker detection, pose, view matrix
    │   ├── CameraCalibration   intrinsics, distortion, YAML load/save, OpenGL projection
    │   ├── DepthEstimator      metric depth map: MiDaS (learned) or edge heuristics
    │   ├── Pose                marker pose and the OpenCV-to-OpenGL view matrix
    │   └── PoseFilter          pose smoothing (One-Euro) and the IPPE ambiguity choice
    ├── scene/
    │   └── Scene               list of virtual objects
    └── render/
        ├── Renderer            draw order and depth state
        ├── VirtualObject       mesh + transform relative to the marker
        ├── Shader              GLSL compile/link with error reporting, uniforms
        ├── Texture2D           camera frame texture
        ├── Window              GLFW window and OpenGL context
        ├── FullscreenQuad      background geometry
        └── Mesh, CubeMesh      geometry
```

## Build

Developed and tested on macOS (Apple Silicon).

### 1. Tools

```bash
brew install cmake ninja pkg-config
```

### 2. vcpkg

```bash
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg && ./bootstrap-vcpkg.sh
```

Tell the build where vcpkg is (add this to `~/.zshrc`):

```bash
export VCPKG_ROOT=/path/to/vcpkg
```

The libraries listed in `vcpkg.json` (GLFW, GLM, GLAD, Catch2, OpenCV) are downloaded and built automatically the first time you configure. Nothing is installed system-wide: the libraries go to `build/vcpkg_installed/` and the compiled-package cache to `.vcpkg-cache/`, both inside the repo.


### 3. ARch

```bash
mkdir -p .vcpkg-cache      # once per clone: vcpkg's package cache
cmake --preset vcpkg
cmake --build build
```

The first configure takes 20–40 minutes, mostly OpenCV. Later configures, including after `rm -rf build`, restore the packages from `.vcpkg-cache/` in a minute or two.

To remove everything vcpkg built for this repo: `rm -rf build .vcpkg-cache`.


## Run

1. Print `assets/markers/aruco_6x6_250_id0.png` so that the black square measures **5.3 cm**. For another size, change `markerLength` in `AppConfig` (`src/app/AppConfig.h`). `./build/ARch --make-marker [ID]` writes a fresh copy.
2. Calibrate the camera once (see below).
3. Start the app and point the camera at the marker:

```bash
./build/ARch                         # normal mode
./build/ARch --debug                 # adds depth / occlusion windows and marker outlines
./build/ARch --depth edges           # learned | edges | gradient | marker
./build/ARch --camera 1 --calib my.yaml --no-occlusion
./build/ARch --marker 3              # anchor on marker ID 3 instead of 0
```

`--calib` paths are relative to the current directory.

`Esc` quits. On first launch macOS asks for camera access.

Shaders are copied from `assets/shaders/` to `build/shaders/` on every build and loaded from the folder next to the executable, so the app can be started from any directory.

### Camera calibration

Without calibration the app uses a guessed focal length (1000 px) and no lens distortion: the cube still sits on the marker, but every distance is off by an unknown factor.

```bash
./build/ARch --make-board    # writes charuco_board_a4.png: print A4 landscape at 100 %, keep it flat
./build/ARch --calibrate     # SPACE = add view (15+), C = calibrate and save, ESC = quit
```

Take views with the board tilted in different directions, near and far, and covering the corners of the image (the dots show where you already have data). An RMS below 0.5 px is good.
The result is written to `calibration/calibration.yaml` in the repo (not in git) and loaded automatically, so it survives `rm -rf build`. `--calib FILE` uses another file for both `--calibrate` and normal runs.
If the file was made at another resolution with the same aspect ratio, it is rescaled.

With a calibration that includes distortion, poses are solved on the raw image with the full lens model, and the background is undistorted (`cv::remap`) so that the pinhole OpenGL projection matches it.

### Occlusion (depth model)

Real occlusion uses MiDaS v2.1 small (ONNX, run with OpenCV's `dnn` module on a worker thread). Download `midas_v21_small_256.onnx` (for example from the Hugging Face repo `Heliosoph/midas-small-onnx`) and put it in `assets/models/`; it is copied next to the executable on build. The network gives relative inverse depth; the marker, whose distance is known from its pose, sets the metric scale every frame.

Without the model file, or if the file cannot be loaded, the app falls back to the edge heuristic.
If depth looks inverted or noisy, flip `depthModelExpectsBGR` in `AppConfig`.

### Settings

Tunable values are gathered in `AppConfig` at the top of `src/app/AppConfig.h`: camera index, marker size, object size and material, depth method, occlusion threshold, and clip planes.

## Tests

Unit tests cover the camera math: the OpenCV-to-OpenGL pose conversion, the
projection built from the intrinsics, the calibration file (YAML round trip,
rescaling to another resolution), pose tracking (filter, ambiguity choice) and the
command line. They need no camera or window.

```bash
ctest --test-dir build --output-on-failure
```

## Checks and CI

Three extra build presets, each in its own build folder:

| Preset | What it finds | Build folder |
|---|---|---|
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer: out-of-bounds access, use after free, leaks (Linux only), signed overflow, misaligned access | `build-asan/` |
| `tsan` | ThreadSanitizer: data races and lock-order problems, e.g. between the app and the depth worker thread | `build-tsan/` |
| `tidy` | clang-tidy static analysis with the checks in `.clang-tidy`; any finding fails the build | `build-tidy/` |

```bash
cmake --preset asan && cmake --build build-asan && ctest --test-dir build-asan --output-on-failure
cmake --preset tsan && cmake --build build-tsan && ./build-tsan/ARch   # races show up in the running app
brew install llvm gitleaks                                            # once, for clang-tidy and gitleaks
cmake --preset tidy && cmake --build build-tidy
gitleaks git --redact .                                               # secrets anywhere in the git history
```

The sanitizers stop at the first finding and print a stack trace. Suppressions for third-party libraries go in `ci/lsan.supp` and `ci/tsan.supp`.

**CI** runs the same checks on every push, on GitHub (`.github/workflows/ci.yml`): a gitleaks scan of the whole history, the `asan` and `tsan` builds with all tests and a smoke test (`ARch --make-marker`), and the `tidy` build. The jobs run on Linux without a camera or display. The vcpkg libraries are built once and cached, so the first pipeline takes 30–60 minutes and later ones a few minutes.

On GitHub, the actions are pinned to commits rather than tags, and Dependabot (`.github/dependabot.yml`) proposes updates once a month.

## Git hooks

Commits and pushes are checked by [pre-commit](https://pre-commit.com) (`.pre-commit-config.yaml`):

- **pre-commit:** clang-format on staged C++ files (style in `.clang-format`), trailing whitespace, final newline, YAML/JSON syntax, no files over 2 MB, no private keys, and a gitleaks scan for secrets in the staged changes.
- **pre-push:** configure (first time only), build, run all tests and a smoke test (`ARch --make-marker`, no camera needed). The push is aborted if anything fails.

One-time setup per clone:

```bash
brew install pre-commit
pre-commit install          # installs both hooks
```

When a hook fixes a file (formatting, whitespace), the commit stops: review the change, `git add` it and commit again. `pre-commit run --all-files` runs the commit hooks by hand; `--no-verify` skips them once.

## Limitations

- **Learned depth is an estimate.** Its scale comes from one small marker, so it is accurate near the marker and less so far from it. Depth lags the image by the inference time (one to a few frames).
- **Lighting is estimated.** The key light direction is found only when a light source is visible in the frame; otherwise the last known (initially overhead) direction is kept.
- **Single anchor marker.** Only the marker with the anchor ID (`--marker`, default 0) places the scene; other markers are ignored. If the anchor is out of view for more than 0.2 s, the objects disappear.
- **One test object.** The scene contains a cube; there is no model loading yet.

## Roadmap

- Model loading (OBJ / glTF) for furniture placement
- Plane detection for markerless anchoring

## License

MIT. See [LICENSE](LICENSE).
