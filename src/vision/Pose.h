#pragma once
#include <glm/glm.hpp>
#include <opencv2/core.hpp>

// camera or object transformation

struct Pose {
    glm::mat3 R; // rotation
    glm::vec3 t; // transformation
};

struct MarkerPose {
    int id;
    cv::Vec3d rvec;
    cv::Vec3d tvec;
};

