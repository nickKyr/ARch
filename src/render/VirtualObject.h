
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp> // translate, scale, rotate
#include <memory>

// forward declaration
class Mesh;
class Shader;

class VirtualObject {
public:

    VirtualObject(std::shared_ptr<Mesh> mesh);
    
    void setPosition(const glm::vec3& pos);
    
    void setRotation(const glm::vec3& eulerAngles);

    void setScale(const glm::vec3& scale);

    void draw(const Shader& shader,
        const glm::mat4& view,
        const glm::mat4& projection) const;

    void setLocalTransform(const glm::mat4& t) {
        local_ = t; 
    }

    const glm::mat4& getLocalTransform() const {
        return local_;
    }

    void setWorldFromMarker(const glm::mat4& m) {
        markerToWorld_ = m; 
    }
    
    glm::vec3 getWorldPosition() const {
        glm::mat4 worldTransform = markerToWorld_ * local_;
        return glm::vec3(worldTransform[3]);  // Extract position from matrix
    }

private:

    std::shared_ptr<Mesh> mesh_;

    glm::vec3 position_{0.0f};

    glm::vec3 rotation_{0.0f};

    glm::vec3 scale_{1.0f};

    glm::mat4 local_ = glm::mat4(1.0f);         // relative to marker

    glm::mat4 markerToWorld_ = glm::mat4(1.0f); // anchor
};
