#pragma once

#include <string>

#include <glm/glm.hpp>

#include "vision/DepthEstimator.h"

struct Material {
    float specularStrength;
    float shininess;
};

inline constexpr Material kPlastic{0.5f, 32.0f};
inline constexpr Material kMetal{1.0f, 128.0f};
inline constexpr Material kMatte{0.1f, 4.0f};

// Every tunable value of the app. The command line overrides some of them (see CommandLine.h).
struct AppConfig {
    int cameraIndex = 0;
    int anchorId = 0;              // ID of the marker that anchors the scene (--marker ID)
    float markerLength = 0.053f;   // side of the printed marker, metres
    std::string calibrationFile;   // --calib FILE; empty = defaultCalibrationPath()
    float cubeSize = 0.05f;        // metres
    float spinSpeed = 1.0f;        // radians per second

    DepthEstimator::Method depthMethod = DepthEstimator::Method::Learned;
    std::string depthModel = "models/midas_v21_small_256.onnx";   // relative to the executable
    bool depthModelExpectsBGR = true;                             // flip if the depth map looks wrong
    bool occlusionEnabled = true;
    float occlusionThreshold = 0.03f;   // metres

    float zNear = 0.01f;
    float zFar = 100.0f;

    float ambientStrength = 1.5f;              // x measured (linear) room colour
    glm::vec3 objectColor{1.0f, 0.5f, 0.3f};   // sRGB, as picked in a colour picker
    Material material = kMetal;

    double cameraTimeout = 2.0;   // seconds without a frame before giving up
};
