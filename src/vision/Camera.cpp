#include "Camera.h"

Camera::Camera(int index)
{
    if (!cap_.open(index)) {
        throw std::runtime_error("Failed to open camera");
    }

    cap_.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    // Grab one frame to initialize size
    cap_ >> frame_;
    if (frame_.empty()) {
        throw std::runtime_error("Failed to grab initial camera frame");
    }

    width_  = frame_.cols;
    height_ = frame_.rows;
}

bool Camera::grabFrame() {
    if (!cap_.read(frame_)) {
        return false;
    }

    // Convert BGR to RGB
    cv::cvtColor(frame_, frame_, cv::COLOR_BGR2RGB);

    // Flip vertically (OpenCV top-left vs OpenGL bottom-left)
    cv::flip(frame_, frame_, 0);

    return true;
}

const cv::Mat& Camera::frame() const {
    return frame_;
}

const CameraCalibration& Camera::calibration() const
{
    return calib_;
}

int Camera::width() const { return frame_.cols; }
int Camera::height() const { return frame_.rows; }
