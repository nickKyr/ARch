#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "vision/Camera.h"
#include "vision/LightingEstimator.h"
#include "vision/DepthEstimator.h"
#include "render/Texture2D.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/CubeMesh.h"
#include "scene/Scene.h"
#include "../tests/OcclusionDebugger.h"

int main(){
    // ---------------- GLFW ----------------
    glfwInit();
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

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    int fbWidth, fbHeight;
    glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
    glViewport(0, 0, fbWidth, fbHeight);

    glEnable(GL_DEPTH_TEST);

    // ---------------- Vision ----------------
    Camera camera(0);
    std::cout << "Camera initialized: " << camera.width() << "x" << camera.height() << std::endl;
    
    // Create depth estimator SEPARATELY (not passed to camera)
    DepthEstimator depthEstimator(camera.width(), camera.height(), "marker-based");
    LightingEstimator lightingEstimator;

    // ---------------- Rendering ----------------
    Renderer renderer(camera.width(), camera.height());
    Shader bgShader("aux/shaders/background.vert", "aux/shaders/background.frag");
    Shader modelShader("aux/shaders/model_occlusion.vert", "aux/shaders/model_occlusion.frag");

    Texture2D cameraTex(camera.width(), camera.height());
    Scene scene;

    // Add a cube anchored to the ArUco marker
    auto cubeMesh = std::make_shared<CubeMesh>();
    auto cube = std::make_shared<VirtualObject>(cubeMesh);
    
    // Set up local transform relative to the marker
    glm::mat4 local(1.0f);
    local = glm::translate(local, glm::vec3(0.0f, 0.05f, 0.0f)); // 5cm above marker
    local = glm::scale(local, glm::vec3(0.05f));                  // 5cm edge cube
    cube->setLocalTransform(local);
    scene.addObject(cube);

    std::cout << "Cube created and added to scene" << std::endl;
    std::cout << "Waiting for marker detection...\n" << std::endl;

    // Control variables
    bool occlusionEnabled = true;
    float occlusionThreshold = 0.02f;
    bool showDepthDebug = true;
    int frameCount = 0;
    bool markerDetectedBefore = false;

    // ============ MAIN LOOP ============
    while (!glfwWindowShouldClose(window)) {
        
        // ========================================
        // PHASE 1: INPUT & PROCESSING (No OpenGL calls)
        // ========================================
        
        // 1. Capture frame from camera (ONLY captures, no depth estimation)
        camera.grabFrame();  // ← Fixed: No depthEstimator parameter
        
        // 2. Process frame for depth estimation
        const cv::Mat& frame = camera.frame();
        if (occlusionEnabled) {
            depthEstimator.estimateDepth(frame, camera.markerCorners(), 0.5f);
        }
        
        // 3. Estimate lighting
        auto lighting = lightingEstimator.estimateLighting(frame);
        
        // 4. Update camera texture
        cameraTex.update(frame.data);
        
        // ========================================
        // PHASE 2: SETUP MATRICES & TRANSFORMS
        // ========================================
        
        // Calculate view and projection matrices
        glm::mat4 view = camera.getViewMatrix();
        float fovY = glm::radians(60.0f);
        float aspect = float(camera.width()) / float(camera.height());
        glm::mat4 projection = glm::perspective(fovY, aspect, 0.1f, 100.0f);
        
        // Get marker transform and update objects
        glm::mat4 markerTransform;
        bool markerDetected = camera.getMarkerTransform(markerTransform);
        
        // Debug output every 60 frames
        if (frameCount % 60 == 0) {
            if (markerDetected) {
                if (!markerDetectedBefore) {
                    std::cout << "✓ MARKER DETECTED! Cube should now be visible." << std::endl;
                    markerDetectedBefore = true;
                }
                std::cout << "  Marker position: (" 
                          << markerTransform[3][0] << ", "
                          << markerTransform[3][1] << ", "
                          << markerTransform[3][2] << ")" << std::endl;
            } else {
                if (markerDetectedBefore) {
                    std::cout << "✗ Marker lost. Please show the marker to the camera." << std::endl;
                    markerDetectedBefore = false;
                } else {
                    std::cout << "  Searching for marker..." << std::endl;
                }
            }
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
        
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        // --- Draw Background ---
        bgShader.use();  // ← Activate background shader
        cameraTex.bind(0);
        bgShader.setInt("cameraTex", 0);
        renderer.drawBackground(bgShader, cameraTex);
        
        // --- Draw Virtual Objects ---
        // TODO: move all of them in Renderer::drawMesh?
        modelShader.use();  // ← Fixed: Call BEFORE setting uniforms
        

        // debug
        // GLint loc = glGetUniformLocation(modelShader.getID(), "occlusionEnabled");
        // std::cout << "occlusionEnabled location: " << loc << std::endl;

        // loc = glGetUniformLocation(modelShader.getID(), "depthTexture");
        // std::cout << "depthTexture location: " << loc << std::endl;

        // // Check texture
        // GLuint texID = depthEstimator.getDepthTexture();
        // std::cout << "Depth texture ID: " << texID << std::endl;

        // if (loc == -1) {
        //     std::cout << "❌ Uniform not found in shader!" << std::endl;
        // }
        // if (texID == 0) {
        //     std::cout << "❌ Depth texture not created!" << std::endl;
        // }


        // Bind depth texture for occlusion
        if (occlusionEnabled) {
            depthEstimator.bindDepthTexture(1);
            modelShader.setInt("depthTexture", 1);
        }
        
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
        
        // Set matrices
        modelShader.setMat4("view", view);
        modelShader.setMat4("projection", projection);
        
        // Draw the virtual objects
        renderer.drawVirtualObjects(modelShader, scene.objects(), view, projection);
    
        if (showDepthDebug) {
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
                true
            );

            std::vector<glm::vec3> objPositions = {cubePosition};
            OcclusionDebugger::visualizeSideBySide(
                camera.frame(),
                depthEstimator.getDepthMap(),
                objPositions,
                view,
                projection,
                true
            );

            // if (frameCount % 30 == 0) {  // Every 30 frames
            //     // 1. Check marker
            //     glm::mat4 markerTransform;
            //     if (camera.getMarkerTransform(markerTransform)) {
            //         std::cout << "✓ Marker detected" << std::endl;
                    
            //         // 2. Check cube position
            //         if (!scene.objects().empty()) {
            //             glm::vec3 cubePos = scene.objects()[0]->getWorldPosition();
            //             std::cout << "  Cube at: (" << cubePos.x << ", " 
            //                     << cubePos.y << ", " << cubePos.z << ")" << std::endl;
            //         }
                    
            //         // 3. Check depth map
            //         const cv::Mat& depthMap = depthEstimator.getDepthMap();
            //         double minD, maxD;
            //         cv::minMaxLoc(depthMap, &minD, &maxD);
            //         std::cout << "  Depth range: " << minD << " - " << maxD << std::endl;
            //         glm::vec3 cubePos = scene.objects()[0]->getWorldPosition();

            //         glm::vec4 viewSpace = view * glm::vec4(cubePos, 1.0f);
            //         float virtualDepth = -viewSpace.z;
            //         float normalized = (virtualDepth - 0.1f) / 4.9f;

            //         std::cout << "  Virtual depth: " << virtualDepth << " → normalized: " << normalized << std::endl;
            //     } else {
            //         std::cout << "✗ No marker - show marker to camera!" << std::endl;
            //     }
            // }


            cv::Mat highlighted = OcclusionDebugger::highlightOcclusionRegions(
                camera.frame(),
                depthEstimator.getDepthMap(),
                0.02f,
                true
            );
            cv::imshow("Occlusion Regions", highlighted);

        }

        // ========================================
        // PHASE 4: PRESENT
        // ========================================
        
        glfwSwapBuffers(window);
        glfwPollEvents();
        frameCount++;
    }
    
    glfwTerminate();
    return 0;
}
