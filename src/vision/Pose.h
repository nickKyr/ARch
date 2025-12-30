#pragma once
#include <glm/glm.hpp>

// camera or object transformation

struct Pose {
    glm::mat3 R; // rotation
    glm::vec3 t; // transformation
};
