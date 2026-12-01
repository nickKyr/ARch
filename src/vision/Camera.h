#pragma once
#include <optional>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>

#include <glm/glm.hpp>

#include "CameraCalibration.h"
#include "Pose.h"

class Camera {
public:
    struct Settings {
        int index = 0;
        float markerLength = 0.053f;   // side of the printed marker's black square, metres
        std::string calibrationFile;   // empty or missing -> placeholder intrinsics
    };

    // Pose of the anchor marker for the current frame (OpenCV camera frame)
    struct AnchorPose {
        cv::Matx33d R;   // marker -> camera
        cv::Vec3d t;     // metres
        bool fresh;      // detected in this frame
    };

    explicit Camera(const Settings& settings);

    bool grabFrame();

    // Current frame: RGB, undistorted if a calibration with distortion is loaded
    const cv::Mat& frame() const;

    int width() const;

    int height() const;

    // Intrinsics of frame() (undistorted image, no distortion).
    // Use these for the OpenGL projection and anything working on frame().
    const CameraCalibration& calibration() const;

    // Intrinsics of the raw sensor image (with distortion), as loaded from file
    const CameraCalibration& rawCalibration() const { return rawCalib_; }

    // World -> OpenGL camera. World is the marker frame with +Y as the marker normal.
    // Identity until a marker has been seen in the current frame.
    glm::mat4 getViewMatrix() const;

    const std::vector<MarkerPose>& markerPoses() const { return markerPoses_; }

    bool hasPose() const { return hasPose_; }

    const std::optional<AnchorPose>& anchorPose() const { return anchorPose_; }

    float markerLength() const { return settings_.markerLength; }

    // Corners of all detected markers, in frame() pixel coordinates
    const std::vector<std::vector<cv::Point2f>>& markerCorners() const { return markerCorners_; }

    // Debug overlay: draws detected marker outlines onto `image` (never onto frame_)
    void drawMarkers(cv::Mat& image) const {
        if (!markerIds_.empty()) { cv::aruco::drawDetectedMarkers(image, markerCorners_, markerIds_); }
    }

private:
    Settings settings_;

    cv::VideoCapture cap_;

    cv::Mat raw_;     // BGR, as delivered by the camera
    cv::Mat frame_;   // RGB, undistorted

    int width_ = 0;
    int height_ = 0;

    CameraCalibration rawCalib_;      // sensor intrinsics + distortion (used by solvePnP)
    CameraCalibration renderCalib_;   // intrinsics of the undistorted frame (used for rendering)

    bool undistort_ = false;
    cv::Mat undistortMap1_, undistortMap2_;

    cv::aruco::ArucoDetector detector_;

    std::vector<int> markerIds_;
    std::vector<std::vector<cv::Point2f>> rawCorners_;      // as detected, in raw_ pixels
    std::vector<std::vector<cv::Point2f>> markerCorners_;   // in frame_ pixels

    std::vector<MarkerPose> markerPoses_;
    std::optional<AnchorPose> anchorPose_;

    bool hasPose_ = false;
    glm::mat4 viewMatrix_ = glm::mat4(1.0f);

    void setUpCalibration();
    void computePoseFromMarkers();
};
