#include "Camera.h" 

Camera::Camera(int index, float markerLength)
    : markerLength_(markerLength),
      detector_(cv::aruco::getPredefinedDictionary(cv::aruco::DICT_6X6_250))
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

    // Approximate focal length in pixels for a typical 720p webcam.
    // Placeholder until a real calibration file is loaded.
    constexpr float kDefaultFocalPx = 1000.0f;
    calib_.fx = kDefaultFocalPx;
    calib_.fy = kDefaultFocalPx;
    calib_.cx = width_ / 2.0f;
    calib_.cy = height_ / 2.0f;
}

bool Camera::grabFrame() {
    // frame_ stays in OpenCV orientation (row 0 = top) on the CPU.
    // The vertical flip for OpenGL happens only in the shaders.
    if (!cap_.read(frame_)) {
        return false;
    }
    computePoseFromMarkers();                         // detect on the raw BGR frame
    cv::cvtColor(frame_, frame_, cv::COLOR_BGR2RGB);  // RGB for the texture and the estimators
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

void Camera::computePoseFromMarkers() {
    hasPose_ = false;
    markerPoses_.clear();
    anchorPose_.reset();

    detector_.detectMarkers(frame_, markerCorners_, markerIds_);
    if (markerIds_.empty()) {
        return;
    }

    // Marker corners in the marker's own frame, in the order the detector reports
    // them (top-left, top-right, bottom-right, bottom-left). SOLVEPNP_IPPE_SQUARE
    // requires exactly this layout.
    const float h = markerLength_ / 2.0f;
    const std::vector<cv::Point3f> objectPoints = {
        {-h,  h, 0.0f}, { h,  h, 0.0f}, { h, -h, 0.0f}, {-h, -h, 0.0f}};

    const cv::Mat cameraMatrix = calib_.cameraMatrix();
    const cv::Mat distCoeffs = calib_.distCoeffs();

    for (size_t i = 0; i < markerIds_.size(); ++i) {
        cv::Vec3d rvec, tvec;
        if (cv::solvePnP(objectPoints, markerCorners_[i], cameraMatrix, distCoeffs,
                         rvec, tvec, false, cv::SOLVEPNP_IPPE_SQUARE)) {
            markerPoses_.push_back({markerIds_[i], rvec, tvec});
        }
    }
    if (markerPoses_.empty()) {
        return;
    }

    // The first marker anchors the world
    const MarkerPose& anchor = markerPoses_.front();
    cv::Matx33d R;
    cv::Rodrigues(anchor.rvec, R);
    anchorPose_ = AnchorPose{R, anchor.tvec, true};

    viewMatrix_ = viewFromMarkerPose(anchor.rvec, anchor.tvec);
    hasPose_ = true;
}
