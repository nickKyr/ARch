#include "VirtualObject.h"
#include "Shader.h"
#include "Mesh.h"

VirtualObject::VirtualObject(std::shared_ptr<Mesh> mesh)
    : mesh_(std::move(mesh)) {}

void VirtualObject::setPosition(const glm::vec3& pos) {
    position_ = pos;
}

void VirtualObject::setRotation(const glm::vec3& eulerAngles) {
    rotation_ = eulerAngles;
}

void VirtualObject::setScale(const glm::vec3& scale) {
    scale_ = scale;
}


void VirtualObject::draw(const Shader& shader, const glm::mat4& view, const glm::mat4& projection) const {
    // glm::mat4 rotX = glm::rotate(glm::mat4(1.0f), rotation_.x, glm::vec3(1,0,0));
    // glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), rotation_.y, glm::vec3(0,1,0));
    // glm::mat4 rotZ = glm::rotate(glm::mat4(1.0f), rotation_.z, glm::vec3(0,0,1));
    // glm::mat4 model = glm::translate(glm::mat4(1.0f), position_)
    //                 * rotY * rotX * rotZ
    //                 * glm::scale(glm::mat4(1.0f), scale_);

    // glm::mat4 model =
    //     glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -0.1f)) *
    //     glm::scale(glm::mat4(1.0f), glm::vec3(0.05f));

    glm::mat4 model(1.0f);
    model = glm::translate(model, position_);
    model = glm::rotate(model, rotation_.y, glm::vec3(0,1,0));
    model = glm::rotate(model, rotation_.x, glm::vec3(1,0,0));
    model = glm::rotate(model, rotation_.z, glm::vec3(0,0,1));
    model = glm::scale(model, scale_);

    shader.use();
    shader.setMat4("model", model);
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);
    shader.setVec3("lightDir", glm::vec3(-0.3f, -1.0f, -0.2f));
    mesh_->draw();
}
