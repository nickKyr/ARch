#pragma once
#include <opencv2/opencv.hpp>
#include <opencv2/aruco.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "CameraCalibration.h"
#include "Pose.h"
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

    // Marker anchor transform (marker to world)
    bool getMarkerTransform(glm::mat4& outTransform) const;

    const std::vector<MarkerPose>& markerPoses() const {
        return markerPoses_;
    }

    bool hasPose() const { return hasPose_; }

    const std::vector<std::vector<cv::Point2f>>& markerCorners() const {
        return markerCorners_;
    }
    
    // Debug overlay: draws detected marker outlines onto `image` (never onto frame_)
    void drawMarkers(cv::Mat& image) const {
        if (!markerIds_.empty()) {
            cv::aruco::drawDetectedMarkers(image, markerCorners_, markerIds_);
        }
    }

private:
    cv::VideoCapture cap_;
    
    cv::Mat frame_;
    
    int width_; // camera sensor
    
    int height_; // camera sensor
    
    CameraCalibration calib_;
    
    // glm::mat4 viewMatrix_;
    
    // ArUco
    std::vector<int> markerIds_;

    std::vector<std::vector<cv::Point2f>> markerCorners_;

    bool hasPose_ = false;

    // glm::mat4 viewFromMarker_ = glm::mat4(1.0f);

    // Cached transforms
    glm::mat4 viewMatrix_ = glm::mat4(1.0f);
    
    glm::mat4 markerToWorld_ = glm::mat4(1.0f);

    std::vector<MarkerPose> markerPoses_;

    // update viewMatrix_
    void computePoseFromMarkers();    
};
