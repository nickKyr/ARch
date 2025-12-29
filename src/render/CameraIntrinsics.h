#pragma once
#include <glm/glm.hpp>

glm::mat4 buildProjectionFromIntrinsics(
    float fx, float fy,
    float cx, float cy,
    int width, int height,
    float nearPlane, float farPlane
);
