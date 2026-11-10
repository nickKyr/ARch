#pragma once
#include <opencv2/opencv.hpp>
#include <glm/glm.hpp>

/*
Real camera optics measured from  OpenCV calibration.
Converts camera intrinsics to OpenGL projection.
*/

struct CameraCalibration {
    float fx, fy;
    float cx, cy;


    // Build camera matrix from fx, fy, cx, cy
    cv::Mat cameraMatrix()const {
        return (cv::Mat_<double>(3,3) <<
        fx, 0, cx,
        0,  fy, cy,
        0,  0,  1);
    }

    // assume no lens distortion
    cv::Mat distCoeffs()const {
        return cv::Mat::zeros(1, 5, CV_64F);
    }
    
    // OpenGL projection matching these intrinsics (image origin top-left, GL camera looks down -Z)
    glm::mat4 projection(int width, int height, float zNear, float zFar) const {
        glm::mat4 P(0.0f);
        P[0][0] = 2.0f * fx / width;
        P[1][1] = 2.0f * fy / height;
        P[2][0] = 1.0f - 2.0f * cx / width;
        P[2][1] = 2.0f * cy / height - 1.0f;
        P[2][2] = -(zFar + zNear) / (zFar - zNear);
        P[2][3] = -1.0f;
        P[3][2] = -2.0f * zFar * zNear / (zFar - zNear);
        return P;
    }

};
