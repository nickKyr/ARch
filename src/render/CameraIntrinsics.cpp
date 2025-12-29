#include "CameraIntrinsics.h"
#include <glm/gtc/matrix_transform.hpp>


/*
A real camera projects 3D points
fx, fy: focal length in pixels
cx, cy; principal point (optical center)
(X, Y, Z): 3-D point in camera space
x,y: projected pixel location

[ fx  0  cx ] [ X ]   [ x ]
[ 0  fy  cy ] [ Y ] = [ y ]
[ 0   0   1 ] [ Z ]   [ 1 ]
*/

glm::mat4 buildProjectionFromIntrinsics(
    const CameraCalibration& calibration,
    int width, int height,
    float nearPlane, float farPlane
) {
    float fx = calibration.fx;
    float fy = calibration.fy;
    float cx = calibration.cx;
    float cy = calibration.cy;

    float left   = -cx * nearPlane / fx;
    float right  = (width - cx) * nearPlane / fx;
    float bottom = -(height - cy) * nearPlane / fy;
    float top    = cy * nearPlane / fy;

    return glm::frustum(left, right, bottom, top, nearPlane, farPlane);
}
