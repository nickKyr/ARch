#pragma once

#include <memory>

#include <glm/glm.hpp>

class Mesh;
class Shader;

// A mesh placed in the world. The world frame is the marker frame
// (origin at the marker centre, +Y along the marker normal).
class VirtualObject {
public:

    explicit VirtualObject(std::shared_ptr<Mesh> mesh);

    // Placement and size relative to the marker
    void setLocalTransform(const glm::mat4& t) { local_ = t; }

    const glm::mat4& getLocalTransform() const { return local_; }

    // Extra rotation about the object's own axes (Euler angles, radians)
    void setRotation(const glm::vec3& eulerAngles) { rotation_ = eulerAngles; }

    glm::mat4 modelMatrix() const;

    glm::vec3 getWorldPosition() const { return glm::vec3(local_[3]); }

    // Sets the "model" uniform and draws; the shader must already be in use
    void draw(const Shader& shader) const;

private:

    std::shared_ptr<Mesh> mesh_;

    glm::mat4 local_{1.0f};

    glm::vec3 rotation_{0.0f};
};