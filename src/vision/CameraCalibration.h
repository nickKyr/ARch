#pragma once
/*
Real camera optics measured from  OpenCV calibration.
Converts camera intrinsics to OpenGL projection.
*/

struct CameraCalibration {
    float fx, fy;
    float cx, cy;
};
