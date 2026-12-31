#pragma once
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <glm/glm.hpp>

/*
Compiles GLSL
Sets uniforms
GPU abstraction
*/
class Shader {
public:
    Shader(const std::string& vertexPath, const std::string& fragmentPath);

    // Owns a GL program: copying would delete it twice
    Shader(const Shader&) = delete;

    Shader& operator=(const Shader&) = delete;

    ~Shader();

    void use() const;

    void setInt(const std::string& name, int value) const;

    void setBool(const std::string& name, bool value) const;

    void setFloat(const std::string& name, float value) const;

    void setMat4(const std::string& name, const glm::mat4& value) const;

    void setVec3(const std::string& name, const glm::vec3& value) const;

    void setVec2(const std::string& name, const glm::vec2& value) const;

    int getID() const { return id; }

private:
    unsigned int id = 0;   // OpenGL shader program ID

    // Uniform name -> location, read once after linking (glGetUniformLocation is a string lookup in
    // the driver; the setters run many times per frame)
    std::unordered_map<std::string, int> uniforms_;
    mutable std::unordered_set<std::string> warnedUnknown_;   // report each unknown name once

    void cacheUniformLocations();
    // Location of `name`, or -1 (ignored by glUniform*) if the program has no such active uniform
    int location(const std::string& name) const;

    unsigned int compileShader(unsigned int type, const std::string& source, const std::string& path);

    std::string loadFile(const std::string& path) const;
};
