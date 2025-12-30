#pragma once
#include <opencv2/opencv.hpp>
#include <opencv2/aruco.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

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

    // Get the camera pose relative to world (from ArUco / SLAM)
    glm::mat4 getViewMatrix() const;

    bool hasPose() const { return hasPose_; }

private:
    cv::VideoCapture cap_;
    
    cv::Mat frame_;
    
    int width_; // camera sensor
    
    int height_; // camera sensor
    
    CameraCalibration calib_;
    
    glm::mat4 viewMatrix_;

    // ArUco
    std::vector<int> markerIds_;

    std::vector<std::vector<cv::Point2f>> markerCorners_;

    cv::Vec3d rvec_, tvec_;   // pose of marker

    bool hasPose_ = false;

    glm::mat4 viewFromMarker_ = glm::mat4(1.0f);
    
    // update viewMatrix_
    void computePoseFromMarkers();    
};
