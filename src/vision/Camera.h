#pragma once
#include <opencv2/opencv.hpp>
#include "CameraCalibration.h"

//output frames for rendering

class Camera {
public:
    Camera(int index = 0);
    bool grabFrame();
    const cv::Mat& frame() const;

    int width() const;
    int height() const;
    const CameraCalibration& calibration() const;

private:
    cv::VideoCapture cap_;
    cv::Mat frame_;
    int width_; // camera sensor
    int height_; // camera sensor
    CameraCalibration calib_;
};
