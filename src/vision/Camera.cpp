#include "Camera.h"

#include <iostream>
#include <stdexcept>

namespace {

// solvePnPGeneric returns 3x1 Mats; read them without relying on Mat -> Vec conversions
cv::Vec3d toVec3d(const cv::Mat& m) {
    cv::Mat d;
    m.convertTo(d, CV_64F);
    return {d.at<double>(0), d.at<double>(1), d.at<double>(2)};
}

cv::aruco::DetectorParameters detectorParameters() {
    cv::aruco::DetectorParameters p;
    // Corners to ~0.1 px instead of ~1 px: they are the only input to the pose
    p.cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;
    return p;
}

}   // namespace

Camera::Camera(const Settings& settings)
    : settings_(settings),
      detector_(cv::aruco::getPredefinedDictionary(cv::aruco::DICT_6X6_250), detectorParameters()),
      filter_(settings.filter) {
    if (!cap_.open(settings_.index)) { throw std::runtime_error("Failed to open camera"); }

    cap_.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    cap_.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    // Grab one frame to initialize size
    cap_ >> raw_;
    if (raw_.empty()) { throw std::runtime_error("Failed to grab initial camera frame"); }

    width_ = raw_.cols;
    height_ = raw_.rows;

    setUpCalibration();
}

void Camera::setUpCalibration() {
    rawCalib_ = CameraCalibration::placeholder(width_, height_);

    if (!settings_.calibrationFile.empty()) {
        if (auto loaded = CameraCalibration::load(settings_.calibrationFile)) {
            if (auto scaled = loaded->scaledTo(width_, height_)) {
                rawCalib_ = *scaled;
                std::cout << "Calibration: " << settings_.calibrationFile << " (fx " << rawCalib_.fx
                          << ", fy " << rawCalib_.fy << ", RMS " << rawCalib_.rms << " px)\n";
            } else {
                std::cerr << "Calibration " << settings_.calibrationFile << " is for " << loaded->imageWidth
                          << "x" << loaded->imageHeight << ", camera delivers " << width_ << "x" << height_
                          << " (different aspect). Recalibrate at this resolution.\n";
            }
        } else {
            std::cerr << "No calibration at '" << settings_.calibrationFile
                      << "'. Using placeholder intrinsics: distances will be off. "
                         "Run `ARch --calibrate` once.\n";
        }
    }

    renderCalib_ = rawCalib_;
    undistort_ = rawCalib_.hasDistortion();
    if (undistort_) {
        // alpha = 0: crop to valid pixels only, so no black curved borders in the background
        const cv::Size size(width_, height_);
        const cv::Mat newK =
            cv::getOptimalNewCameraMatrix(rawCalib_.cameraMatrix(), rawCalib_.distCoeffs(), size, 0.0, size);
        cv::initUndistortRectifyMap(rawCalib_.cameraMatrix(), rawCalib_.distCoeffs(), cv::Mat(), newK, size,
                                    CV_16SC2, undistortMap1_, undistortMap2_);
        renderCalib_.fx = static_cast<float>(newK.at<double>(0, 0));
        renderCalib_.fy = static_cast<float>(newK.at<double>(1, 1));
        renderCalib_.cx = static_cast<float>(newK.at<double>(0, 2));
        renderCalib_.cy = static_cast<float>(newK.at<double>(1, 2));
        renderCalib_.dist = cv::Mat::zeros(1, 5, CV_64F);
    }
}

bool Camera::grabFrame() {
    // frame_ stays in OpenCV orientation (row 0 = top) on the CPU.
    // The vertical flip for OpenGL happens only in the shaders.
    if (!cap_.read(raw_) || raw_.empty()) { return false; }

    // Detect and solve on the raw image with the real distortion model (most accurate)
    computePoseFromMarkers();

    // The image shown and analysed is undistorted, so a pinhole projection matches it
    cv::Mat undistorted;
    if (undistort_) {
        cv::remap(raw_, undistorted, undistortMap1_, undistortMap2_, cv::INTER_LINEAR);
    } else {
        undistorted = raw_;
    }
    cv::cvtColor(undistorted, frame_, cv::COLOR_BGR2RGB);   // RGB for the texture and the estimators
    return true;
}

const cv::Mat& Camera::frame() const { return frame_; }

const CameraCalibration& Camera::calibration() const { return renderCalib_; }

int Camera::width() const { return width_; }

int Camera::height() const { return height_; }

glm::mat4 Camera::getViewMatrix() const { return hasPose_ ? viewMatrix_ : glm::mat4(1.0f); }

void Camera::computePoseFromMarkers() {
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
    markerPoses_.clear();
    markerCorners_.clear();

    detector_.detectMarkers(raw_, rawCorners_, markerIds_);

    // Corners in frame_ (undistorted) coordinates, for the depth estimator and overlays
    markerCorners_.resize(rawCorners_.size());
    for (size_t i = 0; i < rawCorners_.size(); ++i) {
        if (undistort_) {
            cv::undistortPoints(rawCorners_[i], markerCorners_[i], rawCalib_.cameraMatrix(),
                                rawCalib_.distCoeffs(), cv::noArray(), renderCalib_.cameraMatrix());
        } else {
            markerCorners_[i] = rawCorners_[i];
        }
    }

    // Marker corners in the marker's own frame, in the order the detector reports
    // them (top-left, top-right, bottom-right, bottom-left). SOLVEPNP_IPPE_SQUARE
    // requires exactly this layout.
    const float h = settings_.markerLength / 2.0f;
    const std::vector<cv::Point3f> objectPoints = {
        {-h, h, 0.0f}, {h, h, 0.0f}, {h, -h, 0.0f}, {-h, -h, 0.0f}};

    // Solve on the raw corners with the real lens model
    const cv::Mat K = rawCalib_.cameraMatrix();
    const cv::Mat D = rawCalib_.distCoeffs();

    std::optional<RigidPose> measured;   // the anchor, if detected in this frame
    for (size_t i = 0; i < markerIds_.size(); ++i) {
        // Both IPPE solutions, best reprojection error first
        std::vector<cv::Mat> rvecs, tvecs;
        cv::Mat errors;
        const int n = cv::solvePnPGeneric(objectPoints, rawCorners_[i], K, D, rvecs, tvecs, false,
                                          cv::SOLVEPNP_IPPE_SQUARE, cv::noArray(), cv::noArray(), errors);
        if (n <= 0) continue;
        errors.convertTo(errors, CV_64F);

        std::vector<RigidPose> solutions;
        std::vector<double> reprojectionErrors;   // left empty if not reported: then the best one is used
        for (int k = 0; k < n; ++k) {
            solutions.push_back({toVec3d(rvecs[k]), toVec3d(tvecs[k])});
            if (static_cast<int>(errors.total()) == n) reprojectionErrors.push_back(errors.at<double>(k));
        }

        const bool isAnchor = markerIds_[i] == settings_.anchorId;
        const int best = pickPoseSolution(solutions, reprojectionErrors,
                                          isAnchor ? lastMeasured_ : std::optional<RigidPose>{});
        markerPoses_.push_back({markerIds_[i], solutions[best].rvec, solutions[best].tvec});
        if (isAnchor && !measured) measured = solutions[best];
    }

    if (measured) {
        lastMeasured_ = measured;
        lastSeen_ = now;
        cv::Matx33d R;
        cv::Rodrigues(measured->rvec, R);
        anchorPose_ = AnchorPose{R, measured->tvec, true};

        const RigidPose shown = filter_.filter(*measured, now);
        viewMatrix_ = viewFromMarkerPose(shown.rvec, shown.tvec);
        hasPose_ = true;
        return;
    }

    // Anchor not detected: a single missed frame (blur, a finger, a reflection) keeps the last pose
    if (hasPose_ && anchorPose_ && now - lastSeen_ <= settings_.holdTime) {
        anchorPose_->fresh = false;
        return;
    }

    hasPose_ = false;
    anchorPose_.reset();
    lastMeasured_.reset();
    filter_.reset();   // reacquire at the new pose instead of sliding in from the old one

    if (!markerPoses_.empty() && !warnedWrongId_) {
        std::cerr << "Marker " << markerPoses_.front().id << " detected, but the anchor is marker "
                  << settings_.anchorId << ". Start with --marker " << markerPoses_.front().id
                  << " to use it.\n";
        warnedWrongId_ = true;
    }
}
