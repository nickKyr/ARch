#include "DepthEstimator.h"

#include <opencv2/imgproc.hpp>

namespace {

constexpr float kFarDepth = 0.9f;

cv::Mat rectKernel(int size) {
    return cv::getStructuringElement(cv::MORPH_RECT, cv::Size(size, size));
}

} // namespace

DepthEstimator::DepthEstimator(int width, int height, Method method)
    : width_(width), height_(height), method_(method),
      depthMap_(height, width, CV_32F, cv::Scalar(kFarDepth)) {
    glGenTextures(1, &depthTexture_);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, width, height, 0,
                 GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

DepthEstimator::~DepthEstimator() {
    glDeleteTextures(1, &depthTexture_);
}

void DepthEstimator::estimateDepth(
    const cv::Mat& rgbFrame,
    const std::vector<std::vector<cv::Point2f>>& markerCorners,
    float markerDepth) {
    CV_Assert(rgbFrame.cols == width_ && rgbFrame.rows == height_);

    cv::Mat gray;
    cv::cvtColor(rgbFrame, gray, cv::COLOR_RGB2GRAY);

    switch (method_) {
        case Method::EdgeBased:
            estimateFromEdges(gray);
            break;
        case Method::VerticalGradient:
            estimateFromVerticalGradient(gray);
            break;
        case Method::MarkerBased:
            estimateFromMarker(gray, markerCorners, markerDepth);
            break;
    }

    uploadDepthToGPU();
}

void DepthEstimator::bindDepthTexture(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
}

void DepthEstimator::estimateFromEdges(const cv::Mat& gray) {
    cv::Mat edges, blurred;
    cv::Canny(gray, edges, 50, 150);
    cv::dilate(edges, edges, rectKernel(5));
    cv::GaussianBlur(edges, blurred, cv::Size(15, 15), 5.0);

    // Edge strength 0..255 maps to depth 1.0 (no edge, far) .. 0.3 (strong edge, near)
    blurred.convertTo(depthMap_, CV_32F, -0.7 / 255.0, 1.0);
}

void DepthEstimator::estimateFromVerticalGradient(const cv::Mat& gray) {
    // Base layer: top row far (0.9), bottom row nearer (0.5)
    for (int y = 0; y < height_; ++y) {
        const float rowDepth = kFarDepth - 0.4f * static_cast<float>(y) / height_;
        depthMap_.row(y).setTo(rowDepth);
    }

    // Pixels on edges are pulled towards the camera
    cv::Mat edges;
    cv::Canny(gray, edges, 30, 100);

    cv::Mat nearDepth = depthMap_ * 0.5f;
    cv::min(nearDepth, 0.3, nearDepth);
    nearDepth.copyTo(depthMap_, edges);

    cv::GaussianBlur(depthMap_, depthMap_, cv::Size(21, 21), 8.0);
}

void DepthEstimator::estimateFromMarker(
    const cv::Mat& gray,
    const std::vector<std::vector<cv::Point2f>>& markerCorners,
    float markerDepth) {
    depthMap_.setTo(kFarDepth);

    if (markerCorners.empty()) {
        return;
    }

    // The marker's bounding box sits at the reference depth
    const cv::Rect markerRect =
        cv::boundingRect(markerCorners.front()) & cv::Rect(0, 0, width_, height_);
    if (markerRect.area() > 0) {
        depthMap_(markerRect).setTo(markerDepth);
    }

    // Anything with edges is assumed to be between the marker and the camera
    cv::Mat edges;
    cv::Canny(gray, edges, 40, 120);
    cv::dilate(edges, edges, rectKernel(7));
    depthMap_.setTo(markerDepth * 0.7f, edges);

    cv::GaussianBlur(depthMap_, depthMap_, cv::Size(25, 25), 10.0);
}

void DepthEstimator::uploadDepthToGPU() {
    // depthMap_ is top-down like the camera frame; the shader flips Y when sampling
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_,
                    GL_RED, GL_FLOAT, depthMap_.ptr<float>());
}