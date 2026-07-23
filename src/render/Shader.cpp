#include "Shader.h"
#include <glad/glad.h>
#include <fstream>
#include <sstream>
#include <iostream>

Shader::Shader(const std::string& vsPath,
               const std::string& fsPath) {
    std::string vsCode = loadFile(vsPath);
    std::string fsCode = loadFile(fsPath);

    const char* vsrc = vsCode.c_str();
    const char* fsrc = fsCode.c_str();

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsrc, nullptr);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsrc, nullptr);
    glCompileShader(fs);

    id = glCreateProgram();
    glAttachShader(id, vs);
    glAttachShader(id, fs);
    glLinkProgram(id);

    glDeleteShader(vs);
    glDeleteShader(fs);
}

Shader::~Shader() {
    glDeleteProgram(id);
}

void Shader::use() const {
    glUseProgram(id);
}

void Shader::setMat4(const std::string& name,
                     const glm::mat4& m) const {
    glUniformMatrix4fv(
        glGetUniformLocation(id, name.c_str()),
        1, GL_FALSE, &m[0][0]
    );
}

void Shader::setVec3(const std::string& name,
                     const glm::vec3& v) const {
    glUniform3fv(
        glGetUniformLocation(id, name.c_str()),
        1, &v[0]
    );
}

void Shader::setVec2(const std::string& name,
                     const glm::vec2& v) const {
    glUniform2fv(
        glGetUniformLocation(id, name.c_str()),
        1, &v[0]
    );
}

void Shader::setInt(const std::string& name, int value) const {
    glUniform1i(
        glGetUniformLocation(id, name.c_str()),
        value
    );
}

void Shader::setFloat(const std::string& name, float value) const {
    glUniform1f(glGetUniformLocation(id, name.c_str()), value);
}

unsigned int Shader::compileShader(
    unsigned int type, 
    const std::string& source) {
        
    unsigned int shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    int success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[512];
        glGetShaderInfoLog(shader, 512, nullptr, log);
        std::cerr << "Shader compilation error:\n" << log << std::endl;
    }
    return shader;
}

std::string Shader::loadFile(const std::string& path) const{
    std::ifstream file(path);
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}
