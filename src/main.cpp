#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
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

bool DEBUG_MODE = false;


namespace fs = std::filesystem;

// Directory of the running executable. Shaders are deployed next to it
// (build/shaders during development, <bundle>/shaders in a release).
static fs::path executableDir(const char* argv0) {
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

int main(int argc, char* argv[]){

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--debug" || arg == "-d") {
            DEBUG_MODE = true;
        }
    }

    if (DEBUG_MODE) {
        std::cout << "[DEBUG] Debug mode enabled\n";
    }

    // ---------------- GLFW ----------------
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window =
        glfwCreateWindow(1280, 720, "AR Demo", nullptr, nullptr);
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

    int fbWidth, fbHeight;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);

    glEnable(GL_DEPTH_TEST);
    int exitCode = 0;
    try {
        // ---------------- Vision ----------------
        Camera camera(0);
        std::cout << "Camera initialized: " << camera.width() << "x" << camera.height() << std::endl;
        
        // Create depth estimator SEPARATELY (not passed to camera)
        DepthEstimator depthEstimator(camera.width(), camera.height(), "edge-based");
        LightingEstimator lightingEstimator;

        // ---------------- Rendering ----------------
        Renderer renderer;
        const fs::path shaderDir = executableDir(argv[0]) / "shaders";
        Shader bgShader((shaderDir / "background.vert").string(),
                        (shaderDir / "background.frag").string());
        Shader modelShader((shaderDir / "model_occlusion.vert").string(),
                           (shaderDir / "model_occlusion.frag").string());
        
        if (DEBUG_MODE) {
            checkShaderUniform(modelShader); 
        }
        
        Texture2D cameraTex(camera.width(), camera.height());
        Scene scene;

        // Add a cube anchored to the ArUco marker
        auto cubeMesh = std::make_shared<CubeMesh>();
        auto cube = std::make_shared<VirtualObject>(cubeMesh);
        
        // Set up local transform relative to the marker
        glm::mat4 local(1.0f);
        local = glm::translate(local, glm::vec3(0.0f, 0.025f, 0.0f)); // half-edge up: cube rests on the marker
        local = glm::scale(local, glm::vec3(0.05f));                  // 5cm edge cube
        cube->setLocalTransform(local);
        scene.addObject(cube);

        std::cout << "Cube created and added to scene" << std::endl;
        std::cout << "Waiting for marker detection...\n" << std::endl;

        // Control variables
        bool occlusionEnabled = true;
        float occlusionThreshold = 0.02f;
        int frameCount = 0;
        bool markerDetectedBefore = false;

        // ============ MAIN LOOP ============
        while (!glfwWindowShouldClose(window)) {
            
            // ========================================
            // PHASE 1: INPUT & PROCESSING (No OpenGL calls)
            // ========================================
            
            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }

            // 1. Capture frame from camera (ONLY captures, no depth estimation)
            if (!camera.grabFrame()) {   // dropped frame: skip it instead of using stale data
                glfwPollEvents();
                continue;
            }
            
            // 2. Process frame for depth estimation
            const cv::Mat& frame = camera.frame();
            if (occlusionEnabled) {
                depthEstimator.estimateDepth(frame, camera.markerCorners(), 0.5f);
            }
            
            // 3. Estimate lighting
            auto lighting = lightingEstimator.estimateLighting(frame);
            
            // 4. Update camera texture
            // Depth and lighting already ran on the clean frame; outlines go on a copy only
            if (DEBUG_MODE) {
                cv::Mat overlay = frame.clone();
                camera.drawMarkers(overlay);
                cameraTex.update(overlay.data);
            } else {
                cameraTex.update(frame.data);
            }
            
            // ========================================
            // PHASE 2: SETUP MATRICES & TRANSFORMS
            // ========================================
            
            // Calculate view and projection matrices
            glm::mat4 view = camera.getViewMatrix();
            // Same intrinsics as the pose solver, so the overlay registers with the marker
            glm::mat4 projection =
                camera.calibration().projection(camera.width(), camera.height(), 0.01f, 100.0f);
                
            // Get marker transform and update objects
            glm::mat4 markerTransform(1.0f);
            bool markerDetected = camera.getMarkerTransform(markerTransform);
            
            if (DEBUG_MODE) {
                checkDepthComparison(
                    camera,
                    scene,
                    depthEstimator,
                    view,
                    projection,
                    markerTransform,
                    frameCount,
                    markerDetected,
                    markerDetectedBefore,
                    occlusionThreshold
                );
            }
            
            // Update object transforms based on marker
            if (markerDetected) {
                for (auto& obj : scene.objects()) {
                    obj->setWorldFromMarker(markerTransform);
                }
            }
            
            // ========================================
            // PHASE 3: RENDERING (OpenGL calls)
            // ========================================
            
            glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
            glViewport(0, 0, fbWidth, fbHeight);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                
            // --- Draw Background ---
            bgShader.use();  // ← Activate background shader
            cameraTex.bind(0);
            bgShader.setInt("cameraTex", 0);
            renderer.drawBackground(bgShader, cameraTex);
            
            // --- Draw Virtual Objects ---
            // TODO: move all of them in Renderer::drawMesh?
            modelShader.use();  // ← Fixed: Call BEFORE setting uniforms
            modelShader.setVec2("resolution", glm::vec2(fbWidth, fbHeight));

            // Bind depth texture for occlusion
            if (occlusionEnabled) {
                depthEstimator.bindDepthTexture(1);
                modelShader.setInt("depthTexture", 1);
            }

            if (DEBUG_MODE) { checkDepthTexture(frameCount, depthEstimator); }

            // Set occlusion uniforms
            modelShader.setFloat("occlusionEnabled", occlusionEnabled ? 1.0f : 0.0f);
            modelShader.setFloat("occlusionThreshold", occlusionThreshold);
            
            // Set lighting uniforms (estimated from room)
            modelShader.setVec3("lightDir", lighting.lightDirection);
            modelShader.setFloat("ambientStrength", 0.3f + lighting.brightness * 0.2f);
            modelShader.setFloat("roomBrightness", lighting.brightness);
            modelShader.setVec3("ambientColor", lighting.ambientColor);
            
            // Set material properties (glossy plastic)
            // modelShader.setFloat("specularStrength", 0.5f);
            // modelShader.setFloat("shininess", 32.0f);
            
            // Metallic:
            modelShader.setFloat("specularStrength", 1.0f);
            modelShader.setFloat("shininess", 128.0f);
            // Matte (cardboard):
            // modelShader.setFloat("specularStrength", 0.1f);
            // modelShader.setFloat("shininess", 4.0f);
            
            // Set object color
            modelShader.setVec3("objectColor", glm::vec3(1.0f, 0.5f, 0.3f));
            
            // Set camera position for specular calculations
            glm::vec3 camPos = glm::vec3(glm::inverse(view)[3]);
            modelShader.setVec3("cameraPosition", camPos);

            if (DEBUG_MODE) {
                glm::mat4 cubeLocal = scene.objects()[0]->getLocalTransform();
                glm::mat4 cubeWorld = markerTransform * cubeLocal;
                glm::vec3 cubePosition = glm::vec3(cubeWorld[3]);

                OcclusionDebugger::visualizeDepthWithObject(
                    depthEstimator.getDepthMap(),
                    cubePosition,
                    view,
                    projection,
                    camera.width(),
                    camera.height(),
                    false
                );

                std::vector<glm::vec3> objPositions = {cubePosition};
                OcclusionDebugger::visualizeSideBySide(
                    camera.frame(),
                    depthEstimator.getDepthMap(),
                    objPositions,
                    view,
                    projection,
                    false
                );

                checkOcclusionStatus(
                    frameCount, 
                    modelShader, 
                    camera, 
                    scene, 
                    depthEstimator, 
                    view, 
                    occlusionEnabled, 
                    occlusionThreshold
                );
                cv::Mat highlighted = OcclusionDebugger::highlightOcclusionRegions(
                    camera.frame(),
                    depthEstimator.getDepthMap(),
                    false
                );
                cv::imshow("Occlusion Regions", highlighted);
                cv::waitKey(1);

            }


            // Draw the virtual objects
            if (markerDetected) {
                renderer.drawVirtualObjects(modelShader, scene.objects(), view, projection);
            }

            // ========================================
            // PHASE 4: PRESENT
            // ========================================
            
            glfwSwapBuffers(window);
            glfwPollEvents();
            frameCount++;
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
