
#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp> // translate, scale, rotate

// forward declaration
class Mesh;
class Shader;

class VirtualObject {
public:

    VirtualObject(std::shared_ptr<Mesh> mesh);
    
    void setPosition(const glm::vec3& pos);
    
    void setRotation(const glm::vec3& eulerAngles);

    void setScale(const glm::vec3& scale);

    void draw(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const;

private:

    std::shared_ptr<Mesh> mesh_;

    glm::vec3 position_;
    
    glm::vec3 rotation_;
    
    glm::vec3 scale_;
};
