#pragma once

#include <glm/glm.hpp>
#include <opencv2/core.hpp>

// Pose of one detected marker in the OpenCV camera frame
// (X right, Y down, Z forward), as returned by cv::solvePnP.
struct MarkerPose {
    int id;
    cv::Vec3d rvec;
    cv::Vec3d tvec;
};

// View matrix (world -> OpenGL camera) for a marker pose.
// World is the marker frame rotated so that +Y is the marker normal;
// the OpenGL camera has Y up and looks down -Z.
glm::mat4 viewFromMarkerPose(const cv::Vec3d& rvec, const cv::Vec3d& tvec);
