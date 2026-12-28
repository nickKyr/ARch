#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "vision/Camera.h"
#include "vision/LightingEstimator.h"
#include "vision/DepthEstimator.h"
#include "vision/CalibrationTool.h"
#include "render/Texture2D.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/CubeMesh.h"
#include "scene/Scene.h"
#include "../debug/OcclusionDebugger.h"
#include "../debug/mainDebugger.h"

namespace fs = std::filesystem;

namespace {

struct Material {
    float specularStrength;
    float shininess;
};

[[maybe_unused]] constexpr Material kPlastic{0.5f, 32.0f};
constexpr Material kMetal{1.0f, 128.0f};
[[maybe_unused]] constexpr Material kMatte{0.1f, 4.0f};

struct AppConfig {
    int anchorId = 0;   // ID of the marker that anchors the scene (--marker ID)
    int cameraIndex = 0;
    float markerLength = 0.053f;   // side of the printed marker, metres
    std::string calibrationFile;   // --calib FILE; empty = defaultCalibrationPath()
    float cubeSize = 0.05f;        // metres
    float spinSpeed = 1.0f;        // radians per second

    DepthEstimator::Method depthMethod = DepthEstimator::Method::Learned;
    std::string depthModel = "models/midas_v21_small_256.onnx";   // relative to the executable
    bool depthModelExpectsBGR = true;                             // flip if the depth map looks wrong
    bool occlusionEnabled = true;
    float occlusionThreshold = 0.03f;   // metres

    float zNear = 0.01f;
    float zFar = 100.0f;

    float ambientStrength = 1.5f;              // x measured (linear) room colour
    glm::vec3 objectColor{1.0f, 0.5f, 0.3f};   // sRGB, as picked in a colour picker
    Material material = kMetal;
};

// Whole string must be a base-10 int: "abc", "1x" and "" are rejected (std::stoi would throw or accept "1x")
std::optional<int> parseInt(std::string_view s) {
    int value = 0;
    const char* end = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars(s.data(), end, value);
    if (ec != std::errc() || ptr != end) return std::nullopt;
    return value;
}

// Shipped assets (shaders, models) live next to the executable
fs::path resolveNextTo(const fs::path& exeDir, const std::string& p) {
    const fs::path path(p);
    return path.is_absolute() ? path : exeDir / path;
}

// The calibration belongs to the camera, not to a build: keep it out of build/ so that
// `rm -rf build` does not delete it. CMake points this at <repo>/calibration/.
fs::path defaultCalibrationPath() {
#ifdef ARCH_CALIBRATION_DIR
    return fs::path(ARCH_CALIBRATION_DIR) / "calibration.yaml";
#else
    return "calibration.yaml";   // built without CMake: current directory
#endif
}

// A file named on the command line is relative to where the user is, not to the executable
fs::path calibrationPath(const AppConfig& config) {
    if (config.calibrationFile.empty()) return defaultCalibrationPath();
    std::error_code ec;
    const fs::path p = fs::absolute(config.calibrationFile, ec);
    return ec ? fs::path(config.calibrationFile) : p;
}

// The learned method needs the model file, and the file must load. Anything else falls back
// to the edge heuristic rather than stopping the app.
std::unique_ptr<DepthEstimator> makeDepthEstimator(int width, int height, DepthEstimator::Settings settings) {
    using M = DepthEstimator::Method;
    if (settings.method == M::Learned) {
        if (!fs::exists(settings.modelPath)) {
            std::cerr << "Depth model not found at " << settings.modelPath << "\n";
        } else {
            try {
                return std::make_unique<DepthEstimator>(width, height, settings);
            } catch (const std::exception& e) {
                std::cerr << "Cannot use depth model " << settings.modelPath << ": " << e.what() << "\n";
            }
        }
        std::cerr << "Occlusion falls back to the edge heuristic (see README, 'Occlusion').\n";
        settings.method = M::EdgeBased;
    }
    return std::make_unique<DepthEstimator>(width, height, settings);
}

glm::vec3 srgbToLinear(const glm::vec3& c) {
    return glm::vec3(std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f));
}

// Directory of the running executable. Shaders are deployed next to it
// (build/shaders during development, <bundle>/shaders in a release).
fs::path executableDir(const char* argv0) {
    std::error_code ec;
#if defined(__APPLE__)
    char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        fs::path p = fs::canonical(buf, ec);
        if (!ec) return p.parent_path();
    }
#elif defined(__linux__)
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path();
#endif
    return fs::absolute(argv0, ec).parent_path();
}

}   // namespace

int main(int argc, char* argv[]) {
    AppConfig config;
    const fs::path exeDir = executableDir(argv[0]);

    bool debugMode = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc && argv[i + 1][0] != '-';
        if (arg == "--debug" || arg == "-d") {
            debugMode = true;
        } else if (arg == "--calib" && hasValue) {
            config.calibrationFile = argv[++i];
        } else if (arg == "--camera" && hasValue) {
            const auto index = parseInt(argv[++i]);
            if (!index || *index < 0) {
                std::cerr << "--camera needs a camera index (0, 1, ...), got '" << argv[i] << "'\n";
                return 2;
            }
            config.cameraIndex = *index;
        } else if (arg == "--marker" && hasValue) {
            const auto id = parseInt(argv[++i]);
            if (!id || *id < 0 || *id >= 250) {   // DICT_6X6_250
                std::cerr << "--marker needs a marker ID from 0 to 249, got '" << argv[i] << "'\n";
                return 2;
            }
            config.anchorId = *id;
        } else if (arg == "--depth" && hasValue) {
            const std::string m = argv[++i];
            using M = DepthEstimator::Method;
            if (m == "learned") {
                config.depthMethod = M::Learned;
            } else if (m == "edges") {
                config.depthMethod = M::EdgeBased;
            } else if (m == "gradient") {
                config.depthMethod = M::VerticalGradient;
            } else if (m == "marker") {
                config.depthMethod = M::MarkerBased;
            } else {
                std::cerr << "Unknown depth method '" << m << "' (learned, edges, gradient or marker)\n";
                return 2;
            }
        } else if (arg == "--no-occlusion") {
            config.occlusionEnabled = false;
        } else if (arg == "--calibrate") {
            const fs::path out = calibrationPath(config);
            std::error_code ec;
            if (out.has_parent_path()) fs::create_directories(out.parent_path(), ec);
            return runCalibration(config.cameraIndex, out.string());
        } else if (arg == "--make-marker") {
            const auto id = hasValue ? parseInt(argv[++i]) : std::optional<int>(0);
            if (!id || *id < 0 || *id >= 250) {   // DICT_6X6_250
                std::cerr << "--make-marker needs a marker ID from 0 to 249, got '" << argv[i] << "'\n";
                return 2;
            }
            const std::string out = "aruco_6x6_250_id" + std::to_string(*id) + ".png";
            const bool ok = writeMarker(out, *id);
            std::cout << (ok ? "Wrote " : "Failed to write ") << out
                      << "\nPrint it so the black square measures " << config.markerLength * 100.0f
                      << " cm (or measure it and change markerLength).\n";
            return ok ? 0 : 1;
        } else if (arg == "--make-board") {
            const bool ok = writeCalibrationBoard("charuco_board_a4.png");
            std::cout << (ok ? "Wrote charuco_board_a4.png (print A4 landscape, 100%)\n"
                             : "Failed to write charuco_board_a4.png\n");
            return ok ? 0 : 1;
        } else {
            std::cerr << "Unknown argument " << arg
                      << "\n"
                         "Usage: ARch [--debug] [--camera N] [--marker ID] [--calib FILE] "
                         "[--depth learned|edges|gradient|marker] [--no-occlusion]\n"
                         "       ARch --calibrate | --make-marker [ID] | --make-board\n";
            return 2;
        }
    }

    if (debugMode) { std::cout << "[debug] Debug mode enabled\n"; }

    // ---------------- Window and GL context ----------------
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "ARch", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    int exitCode = 0;
    try {
        // Everything that owns GL resources lives in this scope,
        // so it is destroyed before the context is.

        // ---------------- Vision ----------------
        Camera::Settings camSettings;
        camSettings.index = config.cameraIndex;
        camSettings.markerLength = config.markerLength;
        camSettings.anchorId = config.anchorId;
        camSettings.calibrationFile = calibrationPath(config).string();
        Camera camera(camSettings);
        std::cout << "Camera: " << camera.width() << "x" << camera.height() << std::endl;

        DepthEstimator::Settings depthSettings;
        depthSettings.method = config.depthMethod;
        depthSettings.modelPath = resolveNextTo(exeDir, config.depthModel).string();
        depthSettings.modelExpectsBGR = config.depthModelExpectsBGR;
        // Without occlusion no depth is estimated: don't load the network or start its thread
        if (!config.occlusionEnabled) depthSettings.method = DepthEstimator::Method::EdgeBased;
        const auto depthEstimatorPtr = makeDepthEstimator(camera.width(), camera.height(), depthSettings);
        DepthEstimator& depthEstimator = *depthEstimatorPtr;

        LightingEstimator lightingEstimator;

        // ---------------- Rendering ----------------
        const fs::path shaderDir = exeDir / "shaders";
        Shader bgShader((shaderDir / "background.vert").string(), (shaderDir / "background.frag").string());
        Shader modelShader((shaderDir / "model_occlusion.vert").string(),
                           (shaderDir / "model_occlusion.frag").string());

        if (debugMode) { checkShaderUniform(modelShader); }

        Renderer renderer;
        Texture2D cameraTex(camera.width(), camera.height());

        // ---------------- Scene ----------------
        Scene scene;
        auto cube = std::make_shared<VirtualObject>(std::make_shared<CubeMesh>());

        // The unit cube is centred on its origin: lift it by half its size so it rests on the marker
        glm::mat4 local(1.0f);
        local = glm::translate(local, glm::vec3(0.0f, config.cubeSize * 0.5f, 0.0f));
        local = glm::scale(local, glm::vec3(config.cubeSize));
        cube->setLocalTransform(local);
        scene.addObject(cube);

        std::cout << "Waiting for marker " << config.anchorId << "...\n" << std::endl;

        int frameCount = 0;
        bool markerDetectedBefore = false;
        int fbWidth = 0, fbHeight = 0;

        while (!glfwWindowShouldClose(window)) {
            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }

            // ---------------- Capture and analyse ----------------
            if (!camera.grabFrame()) {   // dropped frame: skip it rather than reuse stale data
                glfwPollEvents();
                continue;
            }
            const cv::Mat& frame = camera.frame();

            // ---------------- Camera matrices ----------------
            const bool markerDetected = camera.hasPose();
            const glm::mat4 view = camera.getViewMatrix();
            // Same intrinsics as the pose solver, so the overlay registers with the marker
            const glm::mat4 projection =
                camera.calibration().projection(camera.width(), camera.height(), config.zNear, config.zFar);

            if (config.occlusionEnabled) { depthEstimator.estimateDepth(frame, camera); }
            const auto lighting =
                lightingEstimator.estimateLighting(frame, camera.calibration(), view, markerDetected);

            // The estimators ran on the clean frame; marker outlines go on a copy only
            if (debugMode) {
                cv::Mat overlay = frame.clone();
                camera.drawMarkers(overlay);
                cameraTex.update(overlay.data);
            } else {
                cameraTex.update(frame.data);
            }

            // ---------------- Scene update ----------------
            cube->setRotation(glm::vec3(0.0f, config.spinSpeed * static_cast<float>(glfwGetTime()), 0.0f));

            if (debugMode) {
                checkDepthComparison(camera, scene, depthEstimator, view, projection, frameCount,
                                     markerDetected, markerDetectedBefore, config.occlusionThreshold);
            }

            // ---------------- Render ----------------
            glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
            glViewport(0, 0, fbWidth, fbHeight);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            renderer.drawBackground(bgShader, cameraTex);

            modelShader.use();

            // Occlusion (gl_FragCoord is in framebuffer pixels, hence the framebuffer size)
            modelShader.setVec2("resolution", glm::vec2(fbWidth, fbHeight));
            modelShader.setBool("occlusionEnabled", config.occlusionEnabled);
            modelShader.setFloat("occlusionThreshold", config.occlusionThreshold);
            if (config.occlusionEnabled) {
                depthEstimator.bindDepthTexture(1);
                modelShader.setInt("depthTexture", 1);
            }

            // Lighting estimated from the camera image (linear colours, world-space direction)
            modelShader.setVec3("lightDir", lighting.lightDirection);
            modelShader.setFloat("keyStrength", lighting.keyStrength);
            modelShader.setFloat("ambientStrength", config.ambientStrength);
            modelShader.setVec3("ambientColor", lighting.ambientColor);

            // Material
            modelShader.setVec3("objectColor", srgbToLinear(config.objectColor));
            modelShader.setFloat("specularStrength", config.material.specularStrength);
            modelShader.setFloat("shininess", config.material.shininess);

            // Camera position in world space, for specular highlights
            modelShader.setVec3("cameraPosition", glm::vec3(glm::inverse(view)[3]));

            if (debugMode) {
                checkDepthTexture(frameCount, depthEstimator);

                const glm::vec3 cubePosition = cube->getWorldPosition();

                OcclusionDebugger::visualizeDepthWithObject(depthEstimator.getDepthMap(), cubePosition, view,
                                                            projection, camera.width(), camera.height(),
                                                            false);

                const std::vector<glm::vec3> objectPositions = {cubePosition};
                OcclusionDebugger::visualizeSideBySide(frame, depthEstimator.getDepthMap(), objectPositions,
                                                       view, projection, false);

                checkOcclusionStatus(frameCount, modelShader, camera, scene, depthEstimator, view,
                                     config.occlusionEnabled, config.occlusionThreshold);

                cv::imshow("Occlusion Regions", OcclusionDebugger::highlightOcclusionRegions(
                                                    frame, depthEstimator.getDepthMap(), false));
                cv::waitKey(1);
            }

            if (markerDetected) {
                renderer.drawVirtualObjects(modelShader, scene.objects(), view, projection);
            }

            glfwSwapBuffers(window);
            glfwPollEvents();
            ++frameCount;
        }
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        exitCode = 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}
