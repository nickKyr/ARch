#include "Shader.h"
#include <glad/glad.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>

Shader::Shader(const std::string& vsPath, const std::string& fsPath) {
    const std::string vsCode = loadFile(vsPath);
    const std::string fsCode = loadFile(fsPath);

    GLuint vs = compileShader(GL_VERTEX_SHADER, vsCode, vsPath);
    GLuint fs = 0;
    try {
        fs = compileShader(GL_FRAGMENT_SHADER, fsCode, fsPath);
    } catch (...) {
        glDeleteShader(vs);
        throw;
    }

    id = glCreateProgram();
    glAttachShader(id, vs);
    glAttachShader(id, fs);
    glLinkProgram(id);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint linked = GL_FALSE;
    glGetProgramiv(id, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint len = 0;
        glGetProgramiv(id, GL_INFO_LOG_LENGTH, &len);
        std::string log(std::max(len, 1), '\0');
        glGetProgramInfoLog(id, len, nullptr, log.data());
        glDeleteProgram(id);
        throw std::runtime_error("Shader link failed (" + vsPath + ", " + fsPath + "):\n" + log);
    }
    cacheUniformLocations();
}

void Shader::cacheUniformLocations() {
    GLint count = 0, maxLength = 0;
    glGetProgramiv(id, GL_ACTIVE_UNIFORMS, &count);
    glGetProgramiv(id, GL_ACTIVE_UNIFORM_MAX_LENGTH, &maxLength);

    std::string name(static_cast<size_t>(std::max(maxLength, 1)), '\0');
    for (GLint i = 0; i < count; ++i) {
        GLsizei length = 0;
        GLint size = 0;
        GLenum type = 0;
        glGetActiveUniform(id, static_cast<GLuint>(i), maxLength, &length, &size, &type, name.data());
        std::string uniform(name.data(), static_cast<size_t>(length));
        // Arrays are reported as "name[0]"; the setters use the plain name
        if (uniform.size() > 3 && uniform.compare(uniform.size() - 3, 3, "[0]") == 0)
            uniform.resize(uniform.size() - 3);
        uniforms_[uniform] = glGetUniformLocation(id, uniform.c_str());
    }
}

int Shader::location(const std::string& name) const {
    if (const auto it = uniforms_.find(name); it != uniforms_.end()) return it->second;
    // A typo, or a uniform the GLSL compiler removed because it does not affect the output
    if (warnedUnknown_.insert(name).second) {
        std::cerr << "Shader: no active uniform '" << name << "' (ignored)\n";
    }
    return -1;
}

Shader::~Shader() { glDeleteProgram(id); }

void Shader::use() const { glUseProgram(id); }

void Shader::setMat4(const std::string& name, const glm::mat4& m) const {
    glUniformMatrix4fv(location(name), 1, GL_FALSE, &m[0][0]);
}

void Shader::setVec3(const std::string& name, const glm::vec3& v) const {
    glUniform3fv(location(name), 1, &v[0]);
}

void Shader::setVec2(const std::string& name, const glm::vec2& v) const {
    glUniform2fv(location(name), 1, &v[0]);
}

void Shader::setInt(const std::string& name, int value) const { glUniform1i(location(name), value); }

void Shader::setBool(const std::string& name, bool value) const {
    glUniform1i(location(name), value ? 1 : 0);
}

void Shader::setFloat(const std::string& name, float value) const { glUniform1f(location(name), value); }

unsigned int Shader::compileShader(unsigned int type, const std::string& source, const std::string& path) {
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        GLint len = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
        std::string log(std::max(len, 1), '\0');
        glGetShaderInfoLog(shader, len, nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error("Shader compile failed (" + path + "):\n" + log);
    }
    return shader;
}

std::string Shader::loadFile(const std::string& path) const {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Cannot open shader file: " + path +
                                 " (the shaders/ folder must be next to the ARch executable)");
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}
