#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "vision/Camera.h"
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

    // ---------------- Rendering ----------------
    Renderer renderer(camera.width(), camera.height());
    Shader bgShader("aux/shaders/background.vert", "aux/shaders/background.frag");
    Shader modelShader("aux/shaders/model.vert", "aux/shaders/model.frag");
    modelShader.setVec3("lightDir", glm::normalize(glm::vec3(-0.3f, -1.0f, -0.2f)));
    modelShader.setVec3("objectColor", glm::vec3(1.0f,0.5f,0.3f));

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



    // Add a cube in world coordinates
    auto cubeMesh = std::make_shared<CubeMesh>();
    auto cube = std::make_shared<VirtualObject>(cubeMesh);
    cube->setPosition(glm::vec3(0,0,-1.0f));
    cube->setScale(glm::vec3(0.3f));
    scene.addObject(cube);


    while (!glfwWindowShouldClose(window)) {

        camera.grabFrame();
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
