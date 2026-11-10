#pragma once
#include <glad/glad.h>

/*
Owns VAO/VBO
Draws geometry
*/

class Mesh {
public:
    Mesh() = default;
    
    Mesh(const Mesh&) = delete;
    
    Mesh& operator=(const Mesh&) = delete;
    
    virtual ~Mesh();

    virtual void draw() const = 0;

protected:
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    GLsizei vertexCount_ = 0;
};
