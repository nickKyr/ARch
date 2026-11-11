#include "Pose.h"

#include <glm/gtc/matrix_transform.hpp>
#include <opencv2/calib3d.hpp>

glm::mat4 viewFromMarkerPose(const cv::Vec3d& rvec, const cv::Vec3d& tvec) {
    cv::Matx33d R;
    cv::Rodrigues(rvec, R);

    // Marker -> OpenCV camera (GLM matrices are column-major: m[column][row])
    glm::mat4 markerToCamera(1.0f);
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            markerToCamera[c][r] = static_cast<float>(R(r, c));
        }
    }
    markerToCamera[3] = glm::vec4(static_cast<float>(tvec[0]),
                                  static_cast<float>(tvec[1]),
                                  static_cast<float>(tvec[2]),
                                  1.0f);

    // OpenCV camera (Y down, Z forward) -> OpenGL camera (Y up, Z backward)
    const glm::mat4 cvToGl =
        glm::scale(glm::mat4(1.0f), glm::vec3(1.0f, -1.0f, -1.0f));

    // World (+Y = marker normal) -> marker frame (+Z = marker normal)
    const glm::mat4 worldToMarker =
        glm::rotate(glm::mat4(1.0f), glm::radians(90.0f), glm::vec3(1.0f, 0.0f, 0.0f));

    return cvToGl * markerToCamera * worldToMarker;
}