#pragma once
#include <glad/glad.h>

/*
Upload OpenCV frames
Avoid raw OpenGL calls in main
*/

class Texture2D {
public:

    Texture2D(int width, int height);

    void update(const unsigned char* data);
    
    void bind(int unit = 0) const;

private:

    GLuint id_;

    int width_, height_;
};
