#pragma once
#include <optional>
#include <string>

#include <opencv2/core.hpp>
#include <glm/glm.hpp>

/*
Camera intrinsics (pinhole + lens distortion) and the matching OpenGL projection.
Loaded from a calibration file written by `ARch --calibrate`; falls back to a
placeholder (fx = fy = 1000 px, no distortion) when no file is available.
*/
struct CameraCalibration {
    float fx = 1000.0f, fy = 1000.0f;
    float cx = 0.0f, cy = 0.0f;

    // k1 k2 p1 p2 k3 (OpenCV order). All zero = no distortion.
    cv::Mat dist = cv::Mat::zeros(1, 5, CV_64F);

    int imageWidth = 0;   // image size the intrinsics refer to
    int imageHeight = 0;
    double rms = -1.0;   // reprojection error of the calibration, px; -1 = placeholder

    static CameraCalibration placeholder(int width, int height);

    // Reads / writes OpenCV YAML (camera_matrix, distortion_coefficients, image_width, ...)
    static std::optional<CameraCalibration> load(const std::string& path);
    bool save(const std::string& path) const;

    // Same intrinsics for another resolution with the same aspect ratio
    // (e.g. calibrated at 1920x1080, running at 1280x720). Empty if the aspect differs.
    std::optional<CameraCalibration> scaledTo(int width, int height) const;

    bool isPlaceholder() const { return rms < 0.0; }
    bool hasDistortion() const { return cv::countNonZero(dist) > 0; }

    // Build camera matrix from fx, fy, cx, cy
    cv::Mat cameraMatrix() const { return cv::Mat(cv::Matx33d(fx, 0, cx, 0, fy, cy, 0, 0, 1)); }

    cv::Mat distCoeffs() const { return dist; }

    // OpenGL projection matching these intrinsics (image origin top-left, GL camera looks down -Z).
    // Lens distortion is not representable here: render on undistorted images (see Camera).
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
