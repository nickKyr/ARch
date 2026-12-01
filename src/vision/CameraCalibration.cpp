#include "CameraCalibration.h"

#include <cmath>

CameraCalibration CameraCalibration::placeholder(int width, int height) {
    CameraCalibration c;
    c.fx = c.fy = 1000.0f;   // rough guess for a 720p webcam
    c.cx = width / 2.0f;
    c.cy = height / 2.0f;
    c.imageWidth = width;
    c.imageHeight = height;
    c.rms = -1.0;
    return c;
}

std::optional<CameraCalibration> CameraCalibration::load(const std::string& path) {
    cv::FileStorage fs;
    try {
        if (!fs.open(path, cv::FileStorage::READ)) return std::nullopt;
    } catch (const cv::Exception&) { return std::nullopt; }

    cv::Mat K, D;
    int w = 0, h = 0;
    double rms = 0.0;
    fs["camera_matrix"] >> K;
    fs["distortion_coefficients"] >> D;
    fs["image_width"] >> w;
    fs["image_height"] >> h;
    fs["rms"] >> rms;
    if (K.rows != 3 || K.cols != 3 || w <= 0 || h <= 0) return std::nullopt;

    K.convertTo(K, CV_64F);
    CameraCalibration c;
    c.fx = static_cast<float>(K.at<double>(0, 0));
    c.fy = static_cast<float>(K.at<double>(1, 1));
    c.cx = static_cast<float>(K.at<double>(0, 2));
    c.cy = static_cast<float>(K.at<double>(1, 2));
    if (!D.empty()) {
        D.convertTo(c.dist, CV_64F);
        c.dist = c.dist.reshape(1, 1).clone();
    }
    c.imageWidth = w;
    c.imageHeight = h;
    c.rms = rms;
    return c;
}

bool CameraCalibration::save(const std::string& path) const {
    cv::FileStorage fs(path, cv::FileStorage::WRITE);
    if (!fs.isOpened()) return false;
    fs << "image_width" << imageWidth;
    fs << "image_height" << imageHeight;
    fs << "camera_matrix" << cameraMatrix();
    fs << "distortion_coefficients" << dist;
    fs << "rms" << rms;
    return true;
}

std::optional<CameraCalibration> CameraCalibration::scaledTo(int width, int height) const {
    if (width == imageWidth && height == imageHeight) return *this;
    const double sx = static_cast<double>(width) / imageWidth;
    const double sy = static_cast<double>(height) / imageHeight;
    if (std::abs(sx - sy) > 1e-3) return std::nullopt;   // a different crop: intrinsics don't transfer

    CameraCalibration c = *this;
    c.dist = dist.clone();   // distortion coefficients are resolution independent
    c.fx = static_cast<float>(fx * sx);
    c.fy = static_cast<float>(fy * sy);
    // Pixel centres: OpenCV puts pixel i at coordinate i, so scale about -0.5
    c.cx = static_cast<float>((cx + 0.5) * sx - 0.5);
    c.cy = static_cast<float>((cy + 0.5) * sy - 0.5);
    c.imageWidth = width;
    c.imageHeight = height;
    return c;
}
