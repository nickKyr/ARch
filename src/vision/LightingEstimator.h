#pragma once

#include <glm/glm.hpp>
#include <opencv2/core.hpp>

// Rough lighting estimate from image statistics of the camera frame,
// smoothed over time, so virtual objects roughly match the room.
class LightingEstimator {
public:
    struct LightingInfo {
        float brightness = 0.0f;                       // mean luminance, 0..1
        glm::vec3 ambientColor{0.0f};                  // mean frame colour, 0..1
        glm::vec3 lightDirection{0.0f, -1.0f, 0.0f};   // direction the light travels
        float lightIntensity = 0.0f;                   // brightest pixel, 0..1
        float contrast = 0.0f;                         // luminance standard deviation, 0..1
    };

    // rgbFrame: 8-bit RGB. Returns the temporally smoothed estimate.
    const LightingInfo& estimateLighting(const cv::Mat& rgbFrame);

    const LightingInfo& getCurrentLighting() const { return current_; }

private:
    void smooth(const LightingInfo& sample);

    LightingInfo current_{};

    bool initialized_ = false;
};
