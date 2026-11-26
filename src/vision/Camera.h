#pragma once

#include <optional>
#include <opencv2/opencv.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "CameraCalibration.h"
#include "Pose.h"

class Camera {
public:
    
    // Pose of the anchor marker for the current frame (OpenCV camera frame)
    struct AnchorPose {
        cv::Matx33d R;     // marker -> camera
        cv::Vec3d t;       // metres
        bool fresh;        // detected in this frame
    };

    // markerLength: side of the printed marker's black square, in metres
    explicit Camera(int index = 0, float markerLength = 0.053f);
    
    bool grabFrame();
    
    const cv::Mat& frame() const;

    int width() const;
    
    int height() const;
    
    const CameraCalibration& calibration() const;

    // World -> OpenGL camera. World is the marker frame with +Y as the marker normal.
    // Identity until a marker has been seen in the current frame.
    glm::mat4 getViewMatrix() const;

    const std::vector<MarkerPose>& markerPoses() const {
        return markerPoses_;
    }

    bool hasPose() const { return hasPose_; }

    const std::optional<AnchorPose>& anchorPose() const { return anchorPose_; }

    float markerLength() const { return markerLength_; }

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
    
    float markerLength_;

    cv::aruco::ArucoDetector detector_;
    
    // ArUco
    std::vector<int> markerIds_;

    std::vector<std::vector<cv::Point2f>> markerCorners_;

    bool hasPose_ = false;

    // Cached transforms
    glm::mat4 viewMatrix_ = glm::mat4(1.0f);

    std::vector<MarkerPose> markerPoses_;

    std::optional<AnchorPose> anchorPose_;

    // update viewMatrix_
    void computePoseFromMarkers();    
};
