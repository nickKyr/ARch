#include "VirtualObject.h"
#include "Shader.h"
#include "Mesh.h"

#include <chrono>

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


void VirtualObject::draw(const Shader& shader,
                        const glm::mat4& view,
                        const glm::mat4& projection) const {

    // Get current time for rotation animation
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()
    ).count();
    float t = duration / 1000.0f;
    
    // Create animated rotation around Y axis
    glm::mat4 animatedRotation = glm::rotate(
        glm::mat4(1.0f), 
        t,  // Rotate based on time
        glm::vec3(0, 1, 0)  // Rotate around Y axis
    );

    // Apply user-defined rotations
    glm::mat4 rotX = glm::rotate(glm::mat4(1.0f), rotation_.x, glm::vec3(1,0,0));
    glm::mat4 rotY = glm::rotate(glm::mat4(1.0f), rotation_.y, glm::vec3(0,1,0));
    glm::mat4 rotZ = glm::rotate(glm::mat4(1.0f), rotation_.z, glm::vec3(0,0,1));
    
    // Build the local transform with animation
    glm::mat4 localTransform = local_ 
                             * animatedRotation
                             * rotY * rotX * rotZ;
    
    // Final model matrix: marker transform * local transform
    // This anchors the object to the marker in the real world
    glm::mat4 model = markerToWorld_ * localTransform;


    // shader.use();
    shader.setMat4("model", model);
    // shader.setMat4("view", view);
    // shader.setMat4("projection", projection);
    // shader.setVec3("lightDir", glm::vec3(-0.3f, -1.0f, -0.2f));

    // glm::vec3 lightDir = glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f));
    // shader.setVec3("lightDir", lightDir);
    // shader.setVec3("baseColor", glm::vec3(0.2f, 0.8f, 0.3f));
    // shader.setFloat("ambientStrength", 0.35f);

    mesh_->draw();
}
