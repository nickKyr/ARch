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

    calib_.fx = 1000.0f;
    calib_.fy = 1000.0f;
    calib_.cx = width_ / 2.0f;
    calib_.cy = height_ / 2.0f;
}

bool Camera::grabFrame() {
    if (!cap_.read(frame_)) {
        return false;
    }
    // Convert BGR to RGB
    cv::cvtColor(frame_, frame_, cv::COLOR_BGR2RGB);

    // Flip vertically (OpenCV top-left vs OpenGL bottom-left)
    cv::flip(frame_, frame_, 0);
    computePoseFromMarkers();

    return true;
}

const cv::Mat& Camera::frame() const {
    return frame_;
}

const CameraCalibration& Camera::calibration() const
{
    return calib_;
}

int Camera::width() const { return width_; }

int Camera::height() const { return height_; }

glm::mat4 Camera::getViewMatrix() const {
    return hasPose_ ? viewMatrix_ : glm::mat4(1.0f);
}

bool Camera::getMarkerTransform(glm::mat4& outTransform) const {
    if (!hasPose_) return false;
    outTransform = markerToWorld_;
    return true;
}

void Camera::computePoseFromMarkers() {
    // Need to flip back to BGR for ArUco detection
    cv::Mat bgrFrame;
    cv::flip(frame_, bgrFrame, 0);
    cv::cvtColor(bgrFrame, bgrFrame, cv::COLOR_RGB2BGR);

    hasPose_ = false;
    markerPoses_.clear();

    cv::aruco::Dictionary dict =
        cv::aruco::getPredefinedDictionary(cv::aruco::DICT_6X6_250);
    
    cv::Ptr<cv::aruco::Dictionary> dictPtr =
        cv::makePtr<cv::aruco::Dictionary>(dict);

    cv::aruco::detectMarkers(
        bgrFrame,
        dictPtr,
        markerCorners_,
        markerIds_
    );
    
    if (markerIds_.empty())
        return;

    // Draw detected markers
    cv::aruco::drawDetectedMarkers(frame_, markerCorners_, markerIds_);
    
    float markerLength = 0.053f; // 5.3 cm printed marker TODO: add it as a parameter

    std::vector<cv::Vec3d> rvecs, tvecs;

    cv::aruco::estimatePoseSingleMarkers(
        markerCorners_,
        markerLength,
        calib_.cameraMatrix(),
        calib_.distCoeffs(),
        rvecs,
        tvecs
    );

    for (size_t i = 0; i < markerIds_.size(); ++i) {
        markerPoses_.push_back({
            markerIds_[i],
            rvecs[i],
            tvecs[i]
        });
    }

    // rvec_ = rvecs[0];
    // tvec_ = tvecs[0];
    // hasPose_ = true;

    // --- Build marker → camera matrix ---
    cv::Mat R;
    cv::Rodrigues(rvecs[0], R);

    glm::mat4 markerToCamera(1.0f);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            markerToCamera[c][r] = (float)R.at<double>(r,c);

    markerToCamera[3][0] = (float)tvecs[0][0];
    markerToCamera[3][1] = (float)tvecs[0][1];
    markerToCamera[3][2] = (float)tvecs[0][2];

    // OpenCV camera (Y down, Z forward) -> OpenGL camera (Y up, Z backward)
    const glm::mat4 cvToGl =
        glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));

    // World frame = marker frame, rotated so +Y is the marker normal (Y-up),
    // because ArUco's +Z points out of the marker.
    const glm::mat4 worldToMarker =
        glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));

    // View matrix: world -> OpenGL camera
    viewMatrix_ = cvToGl * markerToCamera * worldToMarker;

    // The marker is the world origin, so objects need no extra anchor transform
    markerToWorld_ = glm::mat4(1.0f);

    hasPose_ = true;
}
