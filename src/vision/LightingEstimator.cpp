#include "LightingEstimator.h"

#include <algorithm>
#include <cmath>

#include <opencv2/imgproc.hpp>

namespace {

constexpr float kSmoothing = 0.1f;             // weight of a new sample (brightness, colour)
constexpr float kDirectionSmoothing = 0.05f;   // slower for the light direction
constexpr int kAnalysisWidth = 160;            // lighting is low-frequency: analyse a thumbnail

// A light source must be bright in absolute terms and much brighter than the room
constexpr float kMinSourceLuminance = 0.6f;   // linear (about 0.8 in sRGB)
constexpr float kMinSourceRatio = 4.0f;       // x mean luminance

// Reject "lights" below this elevation (reflections on the table, a screen at eye level)
constexpr float kMinElevation = 0.2f;   // y component of the unit vector towards the light

// A function, not a global: glm::normalize isn't constexpr, and a throwing global initialiser can't be caught
glm::vec3 defaultDirection() { return glm::normalize(glm::vec3(0.2f, -1.0f, -0.35f)); }

}   // namespace

LightingEstimator::LightingEstimator() { current_.lightDirection = defaultDirection(); }

const LightingEstimator::LightingInfo& LightingEstimator::estimateLighting(const cv::Mat& rgbFrame,
                                                                           const CameraCalibration& calib,
                                                                           const glm::mat4& view,
                                                                           bool hasPose) {
    LightingInfo sample = current_;   // anything not measured keeps its current value

    // Thumbnail in linear RGB
    const int w = kAnalysisWidth;
    const int h = std::max(1, rgbFrame.rows * w / rgbFrame.cols);
    cv::Mat small, linear;
    cv::resize(rgbFrame, small, cv::Size(w, h), 0, 0, cv::INTER_AREA);
    small.convertTo(linear, CV_32FC3, 1.0 / 255.0);
    cv::pow(linear, 2.2, linear);   // sRGB -> linear (gamma approximation)

    const cv::Scalar meanColor = cv::mean(linear);
    sample.ambientColor = glm::vec3(static_cast<float>(meanColor[0]), static_cast<float>(meanColor[1]),
                                    static_cast<float>(meanColor[2]));

    cv::Mat lum;
    cv::cvtColor(linear, lum, cv::COLOR_RGB2GRAY);
    cv::Scalar mean, stdDev;
    cv::meanStdDev(lum, mean, stdDev);
    sample.brightness = static_cast<float>(mean[0]);
    sample.contrast = sample.brightness > 1e-4f ? static_cast<float>(stdDev[0] / mean[0]) : 0.0f;

    // Hard, directional light gives a contrasty image; flat overcast light does not
    sample.keyStrength = std::clamp(0.35f + 0.5f * sample.contrast, 0.35f, 1.0f);

    // Brightest blob = candidate light source
    cv::GaussianBlur(lum, lum, cv::Size(5, 5), 0);
    double maxVal = 0.0;
    cv::Point maxLoc;
    cv::minMaxLoc(lum, nullptr, &maxVal, nullptr, &maxLoc);

    sample.lightSourceVisible = false;
    if (hasPose && maxVal > kMinSourceLuminance && maxVal > kMinSourceRatio * sample.brightness) {
        // Thumbnail pixel -> frame pixel -> ray in the OpenCV camera frame
        const float u = (maxLoc.x + 0.5f) * rgbFrame.cols / w;
        const float v = (maxLoc.y + 0.5f) * rgbFrame.rows / h;
        const glm::vec3 rayCv((u - calib.cx) / calib.fx, (v - calib.cy) / calib.fy, 1.0f);
        const glm::vec3 rayGl(rayCv.x, -rayCv.y, -rayCv.z);   // OpenGL camera frame

        // view is rigid: camera -> world rotation is its transpose
        const glm::mat3 cameraToWorld = glm::transpose(glm::mat3(view));
        const glm::vec3 towardsLight = glm::normalize(cameraToWorld * rayGl);

        if (towardsLight.y > kMinElevation) {
            sample.lightDirection = -towardsLight;   // the light travels away from the source
            sample.lightSourceVisible = true;
        }
    }

    smooth(sample);
    return current_;
}

void LightingEstimator::smooth(const LightingInfo& sample) {
    if (!initialized_) {
        current_ = sample;
        initialized_ = true;
        return;
    }

    // Exponential moving average
    current_.brightness = glm::mix(current_.brightness, sample.brightness, kSmoothing);
    current_.ambientColor = glm::mix(current_.ambientColor, sample.ambientColor, kSmoothing);
    current_.keyStrength = glm::mix(current_.keyStrength, sample.keyStrength, kSmoothing);
    current_.contrast = glm::mix(current_.contrast, sample.contrast, kSmoothing);
    current_.lightDirection =
        glm::normalize(glm::mix(current_.lightDirection, sample.lightDirection, kDirectionSmoothing));
    current_.lightSourceVisible = sample.lightSourceVisible;
}
