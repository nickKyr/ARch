#pragma once
#include "Pose.h"
#include <opencv2/opencv.hpp>

/*
Detect ArUco markers
Estimate camera pose
Enables real AR motion
*/

class MarkerTracker {
public:
    bool estimatePose(const cv::Mat& frame, Pose& outPose);
};
