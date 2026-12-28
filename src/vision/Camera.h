#pragma once
#include <chrono>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>

#include <glm/glm.hpp>

#include "CameraCalibration.h"
#include "Pose.h"
#include "PoseFilter.h"

class Camera {
public:
    struct Settings {
        int index = 0;
        float markerLength = 0.053f;   // side of the printed marker's black square, metres
        std::string calibrationFile;   // empty or missing -> placeholder intrinsics
        int anchorId = 0;              // the marker that defines the world; other IDs are ignored
        double holdTime = 0.2;         // seconds the last pose is kept when the anchor is not detected
        PoseFilter::Settings filter;   // smoothing of the displayed pose
    };

    // Pose of the anchor marker (OpenCV camera frame), as measured: unfiltered, so it matches the image
    struct AnchorPose {
        cv::Matx33d R;   // marker -> camera
        cv::Vec3d t;     // metres
        bool fresh;      // detected in this frame; false while the last pose is held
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

    // World -> OpenGL camera. World is the anchor marker frame with +Y as the marker normal.
    // Smoothed over time, and held for Settings::holdTime after the anchor is lost.
    // Identity while there is no pose.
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

    // Tracking state of the anchor across frames
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
    PoseFilter filter_;
    std::optional<RigidPose> lastMeasured_;   // last detected anchor pose, to resolve the IPPE ambiguity
    double lastSeen_ = 0.0;                   // seconds since start_
    bool warnedWrongId_ = false;

    bool hasPose_ = false;
    glm::mat4 viewMatrix_ = glm::mat4(1.0f);

    void setUpCalibration();
    void computePoseFromMarkers();
};
