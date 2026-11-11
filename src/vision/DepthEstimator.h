#pragma once

#include <vector>

#include <glad/glad.h>
#include <opencv2/core.hpp>

// Heuristic, image-based depth estimate used for occlusion.
// Output is a normalised depth map (0 = near, 1 = far) on the CPU and as an R32F texture.
// These are rough approximations from a single RGB frame, not measured depth.
class DepthEstimator {
public:

    enum class Method {
        EdgeBased,         // strong edges are assumed to be near
        VerticalGradient,  // top of the image far, bottom near; edges pulled nearer
        MarkerBased        // marker region at a given depth, edges slightly nearer
    };

    DepthEstimator(int width, int height, Method method);

    ~DepthEstimator();

    DepthEstimator(const DepthEstimator&) = delete;

    DepthEstimator& operator=(const DepthEstimator&) = delete;

    // rgbFrame: 8-bit RGB, same size as given to the constructor.
    // markerCorners / markerDepth are only used by Method::MarkerBased.
    void estimateDepth(
        const cv::Mat& rgbFrame,
        const std::vector<std::vector<cv::Point2f>>& markerCorners,
        float markerDepth);

    const cv::Mat& getDepthMap() const { return depthMap_; }

    GLuint getDepthTexture() const { return depthTexture_; }

    void bindDepthTexture(int unit = 1) const;

private:

    void estimateFromEdges(const cv::Mat& gray);

    void estimateFromVerticalGradient(const cv::Mat& gray);

    void estimateFromMarker(
        const cv::Mat& gray,
        const std::vector<std::vector<cv::Point2f>>& markerCorners,
        float markerDepth);

    void uploadDepthToGPU();

    int width_;

    int height_;

    Method method_;

    cv::Mat depthMap_;   // CV_32F, top-down like the camera frame

    GLuint depthTexture_ = 0;
};