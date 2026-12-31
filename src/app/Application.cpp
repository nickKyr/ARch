#include "app/Application.h"

#include <cmath>
#include <iostream>
#include <vector>

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>

#include "app/Paths.h"
#include "render/CubeMesh.h"
#include "render/TextureUnits.h"
#include "render/VirtualObject.h"
#include "../../debug/OcclusionDebugger.h"
#include "../../debug/mainDebugger.h"

namespace fs = std::filesystem;

namespace {

Camera::Settings cameraSettings(const AppConfig& config) {
    Camera::Settings s;
    s.index = config.cameraIndex;
    s.markerLength = config.markerLength;
    s.anchorId = config.anchorId;
    s.calibrationFile = calibrationPath(config).string();
    return s;
}

// The learned method needs the model file, and the file must load. Anything else falls back
// to the edge heuristic rather than stopping the app.
std::unique_ptr<DepthEstimator> makeDepthEstimator(const Camera& camera, const AppConfig& config,
                                                   const fs::path& exeDir) {
    using M = DepthEstimator::Method;
    DepthEstimator::Settings settings;
    settings.method = config.depthMethod;
    settings.modelPath = resolveNextTo(exeDir, config.depthModel).string();
    settings.modelExpectsBGR = config.depthModelExpectsBGR;
    // Without occlusion no depth is estimated: don't load the network or start its thread
    if (!config.occlusionEnabled) settings.method = M::EdgeBased;

    if (settings.method == M::Learned) {
        if (!fs::exists(settings.modelPath)) {
            std::cerr << "Depth model not found at " << settings.modelPath << "\n";
        } else {
            try {
                return std::make_unique<DepthEstimator>(camera.width(), camera.height(), settings);
            } catch (const std::exception& e) {
                std::cerr << "Cannot use depth model " << settings.modelPath << ": " << e.what() << "\n";
            }
        }
        std::cerr << "Occlusion falls back to the edge heuristic (see README, 'Occlusion').\n";
        settings.method = M::EdgeBased;
    }
    return std::make_unique<DepthEstimator>(camera.width(), camera.height(), settings);
}

std::string shaderPath(const fs::path& exeDir, const char* name) {
    return (exeDir / "shaders" / name).string();
}

glm::vec3 srgbToLinear(const glm::vec3& c) {
    return glm::vec3(std::pow(c.r, 2.2f), std::pow(c.g, 2.2f), std::pow(c.b, 2.2f));
}

}   // namespace

Application::Application(const AppConfig& config, bool debug, const fs::path& exeDir)
    : config_(config),
      debug_(debug),
      window_(1280, 720, "ARch"),
      camera_(cameraSettings(config)),
      depthEstimator_(makeDepthEstimator(camera_, config, exeDir)),
      bgShader_(shaderPath(exeDir, "background.vert"), shaderPath(exeDir, "background.frag")),
      modelShader_(shaderPath(exeDir, "model_occlusion.vert"), shaderPath(exeDir, "model_occlusion.frag")),
      cameraTex_(camera_.width(), camera_.height()),
      cube_(std::make_shared<VirtualObject>(std::make_shared<CubeMesh>())) {
    std::cout << "Camera: " << camera_.width() << "x" << camera_.height() << std::endl;
    // Start with a window of the camera's aspect, so there are no bars until the window is resized
    if (camera_.width() > 0) window_.setSize(1280, 1280 * camera_.height() / camera_.width());
    glEnable(GL_DEPTH_TEST);
    if (debug_) checkShaderUniform(modelShader_);

    // The unit cube is centred on its origin: lift it by half its size so it rests on the marker
    glm::mat4 local(1.0f);
    local = glm::translate(local, glm::vec3(0.0f, config_.cubeSize * 0.5f, 0.0f));
    local = glm::scale(local, glm::vec3(config_.cubeSize));
    cube_->setLocalTransform(local);
    scene_.addObject(cube_);
}

int Application::run() {
    std::cout << "Waiting for marker " << config_.anchorId << "...\n" << std::endl;

    while (!window_.shouldClose()) {
        if (window_.isKeyPressed(GLFW_KEY_ESCAPE)) window_.requestClose();

        if (!camera_.grabFrame()) {
            // Dropped frame: skip it rather than reuse stale data. A camera that delivers nothing
            // fails at once, so wait (up to 10 ms, still handling window events) instead of spinning.
            if (cameraLost()) return 1;
            window_.waitEvents(0.01);
            continue;
        }
        firstFailedRead_ = -1.0;

        const FrameState frame = analyseFrame();
        updateScene();
        if (debug_) {
            checkDepthComparison(camera_, scene_, *depthEstimator_, frame.view, frame.projection, frameCount_,
                                 frame.markerDetected, markerDetectedBefore_, config_.occlusionThreshold);
        }
        render(frame);

        window_.swapBuffers();
        window_.pollEvents();
        ++frameCount_;
    }
    return 0;
}

bool Application::cameraLost() {
    const double now = glfwGetTime();
    if (firstFailedRead_ < 0.0) firstFailedRead_ = now;
    if (now - firstFailedRead_ <= config_.cameraTimeout) return false;
    std::cerr << "Camera " << config_.cameraIndex
              << " stopped delivering frames (unplugged, or in use by another app).\n";
    return true;
}

Application::FrameState Application::analyseFrame() {
    const cv::Mat& image = camera_.frame();

    FrameState f;
    f.markerDetected = camera_.hasPose();
    f.view = camera_.getViewMatrix();
    // Same intrinsics as the pose solver, so the overlay registers with the marker
    f.projection =
        camera_.calibration().projection(camera_.width(), camera_.height(), config_.zNear, config_.zFar);

    if (config_.occlusionEnabled) depthEstimator_->estimateDepth(image, camera_);
    f.lighting = lightingEstimator_.estimateLighting(image, camera_.calibration(), f.view, f.markerDetected);

    // The estimators ran on the clean frame; marker outlines go on a copy only
    if (debug_) {
        cv::Mat overlay = image.clone();
        camera_.drawMarkers(overlay);
        cameraTex_.update(overlay.data);
    } else {
        cameraTex_.update(image.data);
    }
    return f;
}

void Application::updateScene() {
    cube_->setRotation(glm::vec3(0.0f, config_.spinSpeed * static_cast<float>(glfwGetTime()), 0.0f));
}

void Application::render(const FrameState& frame) {
    int fbWidth = 0, fbHeight = 0;
    window_.framebufferSize(fbWidth, fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);   // whole framebuffer: the bars stay black

    // Draw into the largest rectangle with the camera's aspect: the image is never stretched, and the
    // projection (built for the camera's aspect) matches the viewport
    const Viewport viewport = fitAspect(fbWidth, fbHeight, camera_.width(), camera_.height());
    if (viewport.empty()) return;   // minimised
    glViewport(viewport.x, viewport.y, viewport.width, viewport.height);

    renderer_.drawBackground(bgShader_, cameraTex_);

    setModelUniforms(frame, viewport);
    if (debug_) showDebugWindows(frame);   // needs the uniforms set

    if (frame.markerDetected) {
        renderer_.drawVirtualObjects(modelShader_, scene_.objects(), frame.view, frame.projection);
    }
}

void Application::setModelUniforms(const FrameState& frame, const Viewport& viewport) {
    modelShader_.use();

    // Occlusion: gl_FragCoord is in framebuffer pixels, so the shader needs the viewport's position and size
    modelShader_.setVec2("viewportOrigin", glm::vec2(viewport.x, viewport.y));
    modelShader_.setVec2("resolution", glm::vec2(viewport.width, viewport.height));
    modelShader_.setBool("occlusionEnabled", config_.occlusionEnabled);
    modelShader_.setFloat("occlusionThreshold", config_.occlusionThreshold);
    if (config_.occlusionEnabled) {
        depthEstimator_->bindDepthTexture(TextureUnit::kDepth);
        modelShader_.setInt("depthTexture", TextureUnit::kDepth);
    }

    // Lighting estimated from the camera image (linear colours, world-space direction)
    modelShader_.setVec3("lightDir", frame.lighting.lightDirection);
    modelShader_.setFloat("keyStrength", frame.lighting.keyStrength);
    modelShader_.setFloat("ambientStrength", config_.ambientStrength);
    modelShader_.setVec3("ambientColor", frame.lighting.ambientColor);

    // Material
    modelShader_.setVec3("objectColor", srgbToLinear(config_.objectColor));
    modelShader_.setFloat("specularStrength", config_.material.specularStrength);
    modelShader_.setFloat("shininess", config_.material.shininess);

    // Camera position in world space, for specular highlights
    modelShader_.setVec3("cameraPosition", glm::vec3(glm::inverse(frame.view)[3]));
}

void Application::showDebugWindows(const FrameState& frame) {
    const cv::Mat& image = camera_.frame();
    const cv::Mat& depth = depthEstimator_->getDepthMap();
    checkDepthTexture(frameCount_, *depthEstimator_);

    const glm::vec3 cubePosition = cube_->getWorldPosition();
    OcclusionDebugger::visualizeDepthWithObject(depth, cubePosition, frame.view, frame.projection,
                                                camera_.width(), camera_.height(), false);

    const std::vector<glm::vec3> objectPositions = {cubePosition};
    OcclusionDebugger::visualizeSideBySide(image, depth, objectPositions, frame.view, frame.projection,
                                           false);

    checkOcclusionStatus(frameCount_, modelShader_, camera_, scene_, *depthEstimator_, frame.view,
                         config_.occlusionEnabled, config_.occlusionThreshold);

    cv::imshow("Occlusion Regions", OcclusionDebugger::highlightOcclusionRegions(image, depth, false));
    cv::waitKey(1);
}
