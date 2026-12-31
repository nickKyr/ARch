#pragma once

#include <string>

struct GLFWwindow;

// GLFW window with a current OpenGL 4.1 core context and GLAD loaded.
// Create it before any GL object and destroy it after the last one (declare it first).
class Window {
public:
    Window(int width, int height, const std::string& title);
    ~Window();

    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const;
    void requestClose();
    bool isKeyPressed(int key) const;

    // Framebuffer size in pixels (larger than the window size on Retina displays)
    void framebufferSize(int& width, int& height) const;

    // Window size in screen coordinates (points on macOS, not pixels)
    void setSize(int width, int height);
    void swapBuffers();
    void pollEvents();
    // Sleeps until an event arrives or `seconds` pass, so waiting does not burn a CPU core
    void waitEvents(double seconds);

private:
    GLFWwindow* window_ = nullptr;
};
