#pragma once

#include <glm/glm.hpp>
#include <opencv2/core.hpp>

#include "CameraCalibration.h"

// Lighting estimate from the camera frame, smoothed over time.
//
// - Ambient colour: mean of the frame in LINEAR RGB (camera pixels are sRGB-encoded).
// - Key light direction: if a light source (lamp, window) is visible as a bright blob, the
//   ray through it is turned into a WORLD-space direction with the camera pose. Otherwise
//   the last known direction is kept (initially: overhead, slightly in front).
// - Key light strength: from image contrast (hard light -> strong shadows -> high contrast).
//
// It is still an estimate: a light behind the camera is never seen. See the README.
class LightingEstimator {
public:
    struct LightingInfo {
        float brightness = 0.0f;                       // mean linear luminance, 0..1
        glm::vec3 ambientColor{0.0f};                  // mean linear frame colour, 0..1
        glm::vec3 lightDirection{0.0f, -1.0f, 0.0f};   // world space, direction the light travels
        float keyStrength = 0.7f;                      // 0..1 multiplier for the directional light
        float contrast = 0.0f;                         // stddev / mean of linear luminance
        bool lightSourceVisible = false;               // this frame
    };

    LightingEstimator();

    // rgbFrame: 8-bit RGB (camera.frame()). calib: its intrinsics.
    // view / hasPose: camera pose, needed to put the light direction in world space.
    const LightingInfo& estimateLighting(const cv::Mat& rgbFrame, const CameraCalibration& calib,
                                         const glm::mat4& view, bool hasPose);

    const LightingInfo& getCurrentLighting() const { return current_; }

private:
    void smooth(const LightingInfo& sample);

    LightingInfo current_{};

    bool initialized_ = false;
};
