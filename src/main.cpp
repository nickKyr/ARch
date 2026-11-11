#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#include "vision/Camera.h"
#include "vision/LightingEstimator.h"
#include "vision/DepthEstimator.h"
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

constexpr Material kPlastic{0.5f, 32.0f};
constexpr Material kMetal{1.0f, 128.0f};
constexpr Material kMatte{0.1f, 4.0f};

struct AppConfig {
    int cameraIndex = 0;
    float markerLength = 0.053f;         // side of the printed marker, metres
    float cubeSize = 0.05f;              // metres
    float spinSpeed = 1.0f;              // radians per second

    DepthEstimator::Method depthMethod = DepthEstimator::Method::EdgeBased;
    float markerDepth = 0.5f;            // normalised depth given to the marker (MarkerBased only)
    bool occlusionEnabled = true;
    float occlusionThreshold = 0.02f;

    float zNear = 0.01f;
    float zFar = 100.0f;

    glm::vec3 objectColor{1.0f, 0.5f, 0.3f};
    Material material = kMetal;
};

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

} // namespace

int main(int argc, char* argv[]) {

    const AppConfig config;

    bool debugMode = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--debug" || arg == "-d") {
            debugMode = true;
        }
    }
    if (debugMode) {
        std::cout << "[debug] Debug mode enabled\n";
    }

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
        Camera camera(config.cameraIndex, config.markerLength);
        std::cout << "Camera: " << camera.width() << "x" << camera.height() << std::endl;

        DepthEstimator depthEstimator(camera.width(), camera.height(), config.depthMethod);
        LightingEstimator lightingEstimator;

        // ---------------- Rendering ----------------
        const fs::path shaderDir = executableDir(argv[0]) / "shaders";
        Shader bgShader((shaderDir / "background.vert").string(),
                        (shaderDir / "background.frag").string());
        Shader modelShader((shaderDir / "model_occlusion.vert").string(),
                           (shaderDir / "model_occlusion.frag").string());

        if (debugMode) {
            checkShaderUniform(modelShader);
        }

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

        std::cout << "Waiting for marker...\n" << std::endl;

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

            if (config.occlusionEnabled) {
                depthEstimator.estimateDepth(frame, camera.markerCorners(), config.markerDepth);
            }
            const auto lighting = lightingEstimator.estimateLighting(frame);

            // The estimators ran on the clean frame; marker outlines go on a copy only
            if (debugMode) {
                cv::Mat overlay = frame.clone();
                camera.drawMarkers(overlay);
                cameraTex.update(overlay.data);
            } else {
                cameraTex.update(frame.data);
            }

            // ---------------- Camera matrices and scene update ----------------
            const bool markerDetected = camera.hasPose();
            const glm::mat4 view = camera.getViewMatrix();
            // Same intrinsics as the pose solver, so the overlay registers with the marker
            const glm::mat4 projection = camera.calibration().projection(
                camera.width(), camera.height(), config.zNear, config.zFar);

            cube->setRotation(glm::vec3(
                0.0f, config.spinSpeed * static_cast<float>(glfwGetTime()), 0.0f));

            if (debugMode) {
                checkDepthComparison(
                    camera, scene, depthEstimator, view, projection,
                    frameCount, markerDetected, markerDetectedBefore,
                    config.occlusionThreshold);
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

            // Lighting estimated from the camera image
            modelShader.setVec3("lightDir", lighting.lightDirection);
            modelShader.setFloat("ambientStrength", 0.3f + lighting.brightness * 0.2f);
            modelShader.setFloat("roomBrightness", lighting.brightness);
            modelShader.setVec3("ambientColor", lighting.ambientColor);

            // Material
            modelShader.setVec3("objectColor", config.objectColor);
            modelShader.setFloat("specularStrength", config.material.specularStrength);
            modelShader.setFloat("shininess", config.material.shininess);

            // Camera position in world space, for specular highlights
            modelShader.setVec3("cameraPosition", glm::vec3(glm::inverse(view)[3]));

            if (debugMode) {
                checkDepthTexture(frameCount, depthEstimator);

                const glm::vec3 cubePosition = cube->getWorldPosition();

                OcclusionDebugger::visualizeDepthWithObject(
                    depthEstimator.getDepthMap(), cubePosition, view, projection,
                    camera.width(), camera.height(), false);

                const std::vector<glm::vec3> objectPositions = {cubePosition};
                OcclusionDebugger::visualizeSideBySide(
                    frame, depthEstimator.getDepthMap(), objectPositions,
                    view, projection, false);

                checkOcclusionStatus(
                    frameCount, modelShader, camera, scene, depthEstimator, view,
                    config.occlusionEnabled, config.occlusionThreshold);

                cv::imshow("Occlusion Regions",
                           OcclusionDebugger::highlightOcclusionRegions(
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
    } 
    catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        exitCode = 1;
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}