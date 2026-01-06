#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "vision/Camera.h"
#include "vision/LightingEstimator.h"
#include "vision/DepthEstimator.h"
#include "render/CameraIntrinsics.h"
#include "render/Texture2D.h"
#include "render/Shader.h"
#include "render/Renderer.h"
#include "render/CubeMesh.h"
#include "scene/Scene.h"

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

    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
    glEnable(GL_DEPTH_TEST);

    // ---------------- Vision ----------------
    Camera camera(0);
    std::cout << "Camera initialized: " << camera.width() << "x" << camera.height() << std::endl;
    DepthEstimator depthEstimator(camera.width(), camera.height(), "marker-based");

    // ---------------- Rendering ----------------
    Renderer renderer(camera.width(), camera.height());
    Shader bgShader("aux/shaders/background.vert", "aux/shaders/background.frag");
    Shader modelShader("aux/shaders/model_occlusion.vert", "aux/shaders/model_occlusion.frag");

    // metallic lighting
    modelShader.setFloat("specularStrength", 1.0f);
    modelShader.setFloat("shininess", 128.0f);
    // matte lighting (cardboard, paper)
    // modelShader.setFloat("specularStrength", 0.1f);
    // modelShader.setFloat("shininess", 4.0f);
    // glossy lighting (plastic)
    // modelShader.setFloat("specularStrength", 0.5f);
    // modelShader.setFloat("shininess", 32.0f);

    // glm::vec3 lightDir = glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f));
    // modelShader.use();
    // modelShader.setVec3("lightDir", lightDir);
    // modelShader.setVec3("baseColor", glm::vec3(0.2f, 0.8f, 0.3f));
    // modelShader.setFloat("ambientStrength", 0.35f);

    Texture2D cameraTex(camera.width(), camera.height());
    // Renderer renderer;
    // CubeMesh cube;
    Scene scene;

    // float nearPlane = -0.1f;
    // float farPlane  = 100.0f;
    // glm::mat4 projection = buildProjectionFromIntrinsics(
    //     camera.calibration(),
    //     camera.width(), 
    //     camera.height(),
    //     nearPlane, 
    //     farPlane
    // );

    // float fovY = glm::radians(60.0f);   // MUST be radians
    // float aspect = float(camera.width()) / float(camera.height());
    // glm::mat4 projection = glm::perspective(
    //     fovY,
    //     aspect,
    //     0.1f,
    //     100.0f
    // );
    // glm::mat4 view = glm::mat4(1.0f);



    // Add a cube anchored to the ArUco marker
    auto cubeMesh = std::make_shared<CubeMesh>();
    auto cube = std::make_shared<VirtualObject>(cubeMesh);
    // cube->setPosition(glm::vec3(0,0,-1.0f));
    // cube->setScale(glm::vec3(0.3f));
    
    // Set up local transform relative to the marker
    // This positions the cube 5cm above the marker center
    glm::mat4 local(1.0f);
    local = glm::translate(local, glm::vec3(0.0f, 0.05f, 0.0f)); // 5 cm above marker
    local = glm::scale(local, glm::vec3(0.05f));          // 5 cm cube
    cube->setLocalTransform(local);

    scene.addObject(cube);

    std::cout << "Cube created and added to scene" << std::endl;
    std::cout << "Waiting for marker detection...\n" << std::endl;

    int frameCount = 0;
    bool markerDetectedBefore = false;
    LightingEstimator lightingEstimator;

    while (!glfwWindowShouldClose(window)) {

        camera.grabFrame(depthEstimator);
        cameraTex.update(camera.frame().data);


        // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // renderer.drawBackground(bgShader, cameraTex);

        // glm::mat4 model =
        //     glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, -2.0f)) *
        //     glm::scale(glm::mat4(1.0f), glm::vec3(0.3f));

        // glm::mat4 view = glm::mat4(1.0f); // camera at origin

        // renderer.drawMesh(
        //     modelShader,
        //     cube,
        //     model,
        //     view,
        //     projection
        // );


        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glm::mat4 view = camera.getViewMatrix();
        // glm::mat4 projection = buildProjectionFromIntrinsics(
        //     camera.calibration(), 
        //     camera.width(), 
        //     camera.height(), 
        //     0.1f, 100.0f);
        // OR
        float fovY = glm::radians(60.0f);   // MUST be radians
        float aspect = float(camera.width()) / float(camera.height());
        glm::mat4 projection = glm::perspective(
            fovY,
            aspect,
            0.1f,
            100.0f
        );

        glm::mat4 markerTransform;

        bool markerDetected = camera.getMarkerTransform(markerTransform);
        
        // Debug output every 60 frames (about once per second at 60fps)
        // if (frameCount % 60 == 0) {
        //     if (markerDetected) {
        //         if (!markerDetectedBefore) {
        //             std::cout << "✓ MARKER DETECTED! Cube should now be visible." << std::endl;
        //             markerDetectedBefore = true;
        //         }
        //         // Print marker position
        //         std::cout << "  Marker position: (" 
        //                   << markerTransform[3][0] << ", "
        //                   << markerTransform[3][1] << ", "
        //                   << markerTransform[3][2] << ")" << std::endl;
        //     } else {
        //         if (markerDetectedBefore) {
        //             std::cout << "✗ Marker lost. Please show the marker to the camera." << std::endl;
        //             markerDetectedBefore = false;
        //         } else {
        //             std::cout << "  Searching for marker..." << std::endl;
        //         }
        //     }
        // }

        if (markerDetected) {
            for (auto& obj : scene.objects()) {
                obj->setWorldFromMarker(markerTransform);
            }
        }

        auto lighting = lightingEstimator.estimateLighting(camera.frame());
        // lighting related
        modelShader.setVec3("lightDir", lighting.lightDirection);
        modelShader.setFloat("ambientStrength", 0.3f + lighting.brightness * 0.2f);
        modelShader.setFloat("roomBrightness", lighting.brightness);
        modelShader.setVec3("ambientColor", lighting.ambientColor);
        modelShader.setFloat("specularStrength", 0.5f);
        modelShader.setFloat("shininess", 32.0f);
        // occlusion related
        modelShader.setInt("depthTexture", 1);
        modelShader.setFloat("occlusionEnabled", 1.0f);
        modelShader.setFloat("occlusionThreshold", 0.02f);

        modelShader.setVec3("objectColor", glm::vec3(1.0f,0.5f,0.3f));

        renderer.drawBackground(bgShader, cameraTex);
        renderer.drawVirtualObjects(
            modelShader, 
            scene.objects(),
            view,
            projection
        );




        glfwSwapBuffers(window);
        glfwPollEvents();
    }

}
