#include "VirtualObject.h"

#include <glm/gtc/matrix_transform.hpp>

#include "Mesh.h"
#include "Shader.h"

VirtualObject::VirtualObject(std::shared_ptr<Mesh> mesh)
    : mesh_(std::move(mesh)) {}

glm::mat4 VirtualObject::modelMatrix() const {
    const glm::mat4 I(1.0f);
    const glm::mat4 rotX = glm::rotate(I, rotation_.x, glm::vec3(1, 0, 0));
    const glm::mat4 rotY = glm::rotate(I, rotation_.y, glm::vec3(0, 1, 0));
    const glm::mat4 rotZ = glm::rotate(I, rotation_.z, glm::vec3(0, 0, 1));
    return local_ * rotY * rotX * rotZ;
}

void VirtualObject::draw(const Shader& shader) const {
    shader.setMat4("model", modelMatrix());
    mesh_->draw();
}