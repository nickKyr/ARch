#pragma once
#include <glad/glad.h>

class FullscreenQuad {
public:

    FullscreenQuad();
    
    FullscreenQuad(const FullscreenQuad&) = delete;
    
    FullscreenQuad& operator=(const FullscreenQuad&) = delete;

    ~FullscreenQuad();

    void draw() const;

private:

    GLuint vao_{0};
    
    GLuint vbo_{0};
};
