#pragma once
#include <glm/glm.hpp>

#include "../vision/CameraCalibration.h"

glm::mat4 buildProjectionFromIntrinsics(
    const CameraCalibration& calibration,
    int width, int height,
    float nearPlane, float farPlane
);
