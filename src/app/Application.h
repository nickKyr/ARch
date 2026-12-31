#pragma once

#include <filesystem>
#include <memory>

#include <glm/glm.hpp>

#include "app/AppConfig.h"
#include "render/Renderer.h"
#include "render/Shader.h"
#include "render/Texture2D.h"
#include "render/Viewport.h"
#include "render/Window.h"
#include "scene/Scene.h"
#include "vision/Camera.h"
#include "vision/DepthEstimator.h"
#include "vision/LightingEstimator.h"

class VirtualObject;

// The AR app: owns the window, the vision pipeline and the scene, and runs the frame loop.
class Application {
public:
    Application(const AppConfig& config, bool debug, const std::filesystem::path& exeDir);

    // Runs until the window is closed or the camera is lost. Returns the exit code.
    int run();

private:
    // What one frame's rendering needs, computed from the camera image
    struct FrameState {
        bool markerDetected;
        glm::mat4 view;         // world -> OpenGL camera
        glm::mat4 projection;   // from the same intrinsics as the pose
        LightingEstimator::LightingInfo lighting;
    };

    // Each frame: analyse -> update the scene -> render
    FrameState analyseFrame();
    void updateScene();
    void render(const FrameState& frame);
    void setModelUniforms(const FrameState& frame, const Viewport& viewport);
    void showDebugWindows(const FrameState& frame);

    // After a failed read: true once no frame has arrived for config_.cameraTimeout
    bool cameraLost();

    AppConfig config_;
    bool debug_;

    // Members are constructed in this order and destroyed in reverse:
    // the window owns the GL context, so it comes first and goes last.
    Window window_;
    Camera camera_;
    std::unique_ptr<DepthEstimator> depthEstimator_;
    LightingEstimator lightingEstimator_;
    Shader bgShader_;
    Shader modelShader_;
    Renderer renderer_;
    Texture2D cameraTex_;
    Scene scene_;
    std::shared_ptr<VirtualObject> cube_;

    int frameCount_ = 0;
    bool markerDetectedBefore_ = false;   // for the debug checks
    double firstFailedRead_ = -1.0;       // glfwGetTime() of the first failed read in a row; -1 = none
};
