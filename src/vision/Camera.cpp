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

// glm::mat4 Camera::getViewMatrix() const {
//     // Identity = camera at origin, no rotation
//     return glm::mat4(1.0f);
// }

// glm::mat4 Camera::getViewMatrix() const {
//     return glm::lookAt(
//         glm::vec3(0,0,0),
//         glm::vec3(0,0,-1),
//         glm::vec3(0,1,0)
//     );
// }

glm::mat4 Camera::getViewMatrix() const {
    if (!hasPose_)
        return glm::mat4(1.0f);

    cv::Mat R;
    cv::Rodrigues(rvec_, R);

    glm::mat4 view(1.0f);

    // Rotation
    view[0][0] =  R.at<double>(0,0);
    view[1][0] =  R.at<double>(0,1);
    view[2][0] =  R.at<double>(0,2);

    view[0][1] =  R.at<double>(1,0);
    view[1][1] =  R.at<double>(1,1);
    view[2][1] =  R.at<double>(1,2);

    view[0][2] =  R.at<double>(2,0);
    view[1][2] =  R.at<double>(2,1);
    view[2][2] =  R.at<double>(2,2);

    // Translation
    view[3][0] = tvec_[0];
    view[3][1] = tvec_[1];
    view[3][2] = tvec_[2];

    // Convert OpenCV → OpenGL coordinate system
    glm::mat4 cvToGl = glm::scale(glm::mat4(1.0f), glm::vec3(1, -1, -1));

    return cvToGl * glm::inverse(view);
}


void Camera::computePoseFromMarkers() {
    hasPose_ = false;

    cv::aruco::Dictionary dict =
        cv::aruco::getPredefinedDictionary(cv::aruco::DICT_6X6_250);
    cv::Ptr<cv::aruco::Dictionary> dictPtr =
        cv::makePtr<cv::aruco::Dictionary>(dict);

    cv::aruco::detectMarkers(
        frame_,
        dictPtr,
        markerCorners_,
        markerIds_
    );
    
    if (markerIds_.empty())
        return;

    float markerLength = 0.10f; // 10 cm marker (IMPORTANT: real size!)

    std::vector<cv::Vec3d> rvecs, tvecs;

    cv::aruco::estimatePoseSingleMarkers(
        markerCorners_,
        markerLength,
        calib_.cameraMatrix(),
        calib_.distCoeffs(),
        rvecs,
        tvecs
    );

    // rvec_ = rvecs[0];
    // tvec_ = tvecs[0];
    // hasPose_ = true;
    
    cv::Mat R;
    cv::Rodrigues(rvecs[0], R);

    glm::mat4 view(1.0f);
    for (int r = 0; r < 3; r++)
        for (int c = 0; c < 3; c++)
            view[c][r] = (float)R.at<double>(r,c);

    view[3][0] = (float)tvecs[0][0];
    view[3][1] = (float)tvecs[0][1];
    view[3][2] = (float)tvecs[0][2];

    // OpenCV → OpenGL fix
    glm::mat4 cvToGl =
        glm::scale(glm::mat4(1.0f), glm::vec3(1, -1, -1));

    viewFromMarker_ = glm::inverse(cvToGl * view);
    hasPose_ = true;
}
