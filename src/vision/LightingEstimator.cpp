#include "LightingEstimator.h"

#include <opencv2/imgproc.hpp>

namespace {

constexpr float kSmoothing = 0.1f;        // weight of the new sample; lower = smoother
constexpr float kGradientScale = 0.01f;   // how strongly image gradients tilt the light

}   // namespace

const LightingEstimator::LightingInfo& LightingEstimator::estimateLighting(const cv::Mat& rgbFrame) {
    LightingInfo sample;

    cv::Mat gray;
    cv::cvtColor(rgbFrame, gray, cv::COLOR_RGB2GRAY);

    cv::Scalar mean, stdDev;
    cv::meanStdDev(gray, mean, stdDev);
    sample.brightness = static_cast<float>(mean[0]) / 255.0f;
    sample.contrast = static_cast<float>(stdDev[0]) / 255.0f;

    const cv::Scalar meanColor = cv::mean(rgbFrame);
    sample.ambientColor = glm::vec3(static_cast<float>(meanColor[0]), static_cast<float>(meanColor[1]),
                                    static_cast<float>(meanColor[2])) /
                          255.0f;

    // The mean brightness gradient hints at which side the light comes from.
    // Start from "above and slightly in front" and tilt by the gradient.
    cv::Mat gradX, gradY;
    cv::Sobel(gray, gradX, CV_32F, 1, 0, 3);
    cv::Sobel(gray, gradY, CV_32F, 0, 1, 3);
    const float dirX = static_cast<float>(cv::mean(gradX)[0]) * kGradientScale;
    const float dirY = static_cast<float>(cv::mean(gradY)[0]) * kGradientScale;   // image Y points down
    sample.lightDirection = glm::normalize(glm::vec3(dirX, -0.8f, dirY - 0.3f));

    double minVal = 0.0, maxVal = 0.0;
    cv::minMaxLoc(gray, &minVal, &maxVal);
    sample.lightIntensity = static_cast<float>(maxVal) / 255.0f;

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
    current_.lightDirection =
        glm::normalize(glm::mix(current_.lightDirection, sample.lightDirection, kSmoothing));
    current_.lightIntensity = glm::mix(current_.lightIntensity, sample.lightIntensity, kSmoothing);
    current_.contrast = glm::mix(current_.contrast, sample.contrast, kSmoothing);
}
