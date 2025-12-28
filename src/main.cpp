#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "render/Shader.h"
#include "render/Primitives.h"

GLuint createCameraTexture(int w, int h) {
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGB,
        w, h, 0,
        GL_BGR, GL_UNSIGNED_BYTE, nullptr
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    return tex;
}

/*
A real camera projects 3D points
fx, fy: focal length in pixels
cx, cy; principal point (optical center)
(X, Y, Z): 3-D point in camera space
x,y: projected pixel location

[ fx  0  cx ] [ X ]   [ x ]
[ 0  fy  cy ] [ Y ] = [ y ]
[ 0   0   1 ] [ Z ]   [ 1 ]
*/
glm::mat4 buildProjectionFromIntrinsics(
    float fx, float fy,
    float cx, float cy,
    float w, float h,
    float nearPlane, float farPlane
) {
    glm::mat4 proj(0.0f);

    proj[0][0] = 2.0f * fx / w;
    proj[1][1] = 2.0f * fy / h;
    proj[2][0] = 1.0f - 2.0f * cx / w;
    proj[2][1] = 2.0f * cy / h - 1.0f;
    proj[2][2] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    proj[2][3] = -1.0f;
    proj[3][2] = -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane);

    return proj;
}

glm::mat4 buildProjectionFromIntrinsics2(
    float fx, float fy,
    float cx, float cy,
    float w, float h,
    float nearPlane, float farPlane
) {
    glm::mat4 proj(0.0f);

    float left   = -cx * nearPlane / fx;
    float right  = (w - cx) * nearPlane / fx;
    float bottom = -(h - cy) * nearPlane / fy;
    float top    = cy * nearPlane / fy;

    proj = glm::frustum(left, right, bottom, top, nearPlane, farPlane);

    return proj;
}

int main() {
    // -------------------------------
    // OpenCV camera
    // -------------------------------
    cv::VideoCapture cap(0);
    cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    cv::Mat frame;
    cap >> frame;

    int width = frame.cols;
    int height = frame.rows;

    // -------------------------------
    // GLFW / OpenGL
    // -------------------------------
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(width, height, "AR Demo", nullptr, nullptr);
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

    // -------------------------------
    // Shaders
    // -------------------------------
    Shader backgroundShader("aux/shaders/background.vert", "aux/shaders/background.frag");
    Shader modelShader("aux/shaders/model.vert", "aux/shaders/model.frag");

    GLuint cameraTex = createCameraTexture(width, height);

    // -------------------------------
    // Camera intrinsics (example values)
    // Replace with real calibration later
    // -------------------------------
    float fx = 900.0f;
    float fy = 900.0f;
    float cx = width / 2.0f;
    float cy = height / 2.0f;

    glm::mat4 projection = buildProjectionFromIntrinsics(
        fx, fy, cx, cy,
        width, height,
        0.1f, 100.0f
    );

    // -------------------------------
    // Fixed pose (placeholder)
    // -------------------------------
    glm::mat4 view = glm::lookAt(
        glm::vec3(0, 1.5f, 3.0f),
        glm::vec3(0, 0.5f, 0),
        glm::vec3(0, 1, 0)
    );

    glm::mat4 model =
        glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, 0)) *
        glm::scale(glm::mat4(1.0f), glm::vec3(0.5f));

    initCube();
    while (!glfwWindowShouldClose(window)) {
        // Create capture camere frame with OpenCV
        cap >> frame;
        
        // Convert BGR to RGB
        cv::cvtColor(frame, frame, cv::COLOR_BGR2RGB);

        // Flip vertically (OpenCV top-left vs OpenGL bottom-left)
        cv::flip(frame, frame, 0);

        // Upload frame to OpenGL texture
        glBindTexture(GL_TEXTURE_2D, cameraTex);
        glTexSubImage2D(
            GL_TEXTURE_2D, 0,
            0, 0,
            width, height,
            GL_RGB, GL_UNSIGNED_BYTE,
            frame.data
        );
        // glTexImage2D(
        //     GL_TEXTURE_2D, 0,
        //     GL_RGB, frame.cols, frame.rows,
        //     0, GL_RGB, GL_UNSIGNED_BYTE,
        //     frame.data
        // );

        // glGenerateMipmap(GL_TEXTURE_2D);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        
        // -------------------------------
        // Draw camera background
        // -------------------------------
        glDisable(GL_DEPTH_TEST);
        backgroundShader.use();
        glActiveTexture(GL_TEXTURE0); // added now
        glBindTexture(GL_TEXTURE_2D, cameraTex);
        // backgroundShader.setInt("cameraTex", 0);
        // Render fullscreen quad
        drawFullscreenQuad();
        glEnable(GL_DEPTH_TEST);

        // -------------------------------
        // Draw virtual object
        // -------------------------------
        // modelShader.use();
        // modelShader.setMat4("projection", projection);
        // modelShader.setMat4("view", view);
        // modelShader.setMat4("model", model);
        // modelShader.setVec3("lightDir", glm::vec3(-0.3f, -1.0f, -0.2f));

        // drawCube(); // Replace with chair mesh later



        // Draw cube
        modelShader.use();
        modelShader.setMat4("projection", projection);
        modelShader.setMat4("view", view);

        // glm::mat4 model =
        //     glm::translate(glm::mat4(1.0f), glm::vec3(0, 0, -2.0f)) *
        //     glm::scale(glm::mat4(1.0f), glm::vec3(0.3f));

        // float t = glfwGetTime();
        // glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(0,0,-2))
        //                 * glm::rotate(glm::mat4(1.0f), t, glm::vec3(0,1,0))
        //                 * glm::scale(glm::mat4(1.0f), glm::vec3(0.3f));
        float t = glfwGetTime();
        float z = -1.0f - sin(t); // move cube back/forth
        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(0,0,z))
                        * glm::scale(glm::mat4(1.0f), glm::vec3(0.3f));

        modelShader.setMat4("model", model);

        glBindVertexArray(cubeVAO);
        glDrawArrays(GL_TRIANGLES, 0, 36);



        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
