#pragma once
#include <glad/glad.h>

class FullscreenQuad {
public:

    FullscreenQuad();

    ~FullscreenQuad();

    void draw() const;

private:

    GLuint vao_{0};
    
    GLuint vbo_{0};
};
