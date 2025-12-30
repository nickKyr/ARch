#pragma once
#include <opencv2/opencv.hpp>

/*
Real camera optics measured from  OpenCV calibration.
Converts camera intrinsics to OpenGL projection.
*/

struct CameraCalibration {
    float fx, fy;
    float cx, cy;


    // Build camera matrix from fx, fy, cx, cy
    cv::Mat cameraMatrix(){
        return (cv::Mat_<double>(3,3) <<
        fx, 0, cx,
        0,  fy, cy,
        0,  0,  1);}

    // assume no lens distortion
    cv::Mat distCoeffs(){
        return cv::Mat::zeros(1, 5, CV_64F);} // assume no lens distortion

};
