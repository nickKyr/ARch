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

// Camera camera;
// Texture2D cameraTex(camera.width(), camera.height());
// CubeMesh cube;

// while (!glfwWindowShouldClose(window)) {
//     camera.grabFrame();
//     cameraTex.update(camera.frame().data);

//     renderer.drawBackground(bgShader, cameraTex);
//     renderer.drawMesh(modelShader, cube, model, view, projection);
// }


// #include "render/CubeMesh.h"

// CubeMesh cube;

// while (!glfwWindowShouldClose(window)) {
//     modelShader.use();
//     modelShader.setMat4("projection", projection);
//     modelShader.setMat4("view", view);
//     modelShader.setMat4("model", model);
//     cube.draw();
// }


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
    Shader bgShader("aux/shaders/background.vert", "aux/shaders/background.frag");
    Shader modelShader("aux/shaders/model.vert", "aux/shaders/model.frag");

    Texture2D cameraTex(camera.width(), camera.height());
    Renderer renderer;
    CubeMesh cube;

    float nearPlane = 0.1f;
    float farPlane  = 100.0f;
    glm::mat4 projection = buildProjectionFromIntrinsics(
        camera.calibration().fx, 
        camera.calibration().fy, 
        camera.calibration().cx, 
        camera.calibration().cy,
        camera.width(), 
        camera.height(),
        nearPlane, 
        farPlane
    );
    glm::mat4 view = glm::mat4(1.0f);

    while (!glfwWindowShouldClose(window)) {

        // test red screen
        // glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
        // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // glfwSwapBuffers(window);
        // glfwPollEvents();

        camera.grabFrame();
        cameraTex.update(camera.frame().data);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        renderer.drawBackground(bgShader, cameraTex);

        glm::mat4 model =
            glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, -2.0f)) *
            glm::scale(glm::mat4(1.0f), glm::vec3(0.3f));

        renderer.drawMesh(
            modelShader,
            cube,
            model,
            view,
            projection
        );

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

}
