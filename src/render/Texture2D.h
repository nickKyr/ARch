#pragma once
#include <glad/glad.h>

/*
Upload OpenCV frames
Avoid raw OpenGL calls in main
*/

class Texture2D {
public:

    Texture2D(int width, int height);

    Texture2D(const Texture2D&) = delete;
    
    Texture2D& operator=(const Texture2D&) = delete;
    
    ~Texture2D();

    void update(const unsigned char* data);
    
    void bind(int unit = 0) const;

private:

    GLuint id_ = 0;

    int width_, height_;
};
