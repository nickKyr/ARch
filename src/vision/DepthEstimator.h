#pragma once

#include <memory>
#include <string>
#include <vector>

#include <glad/glad.h>
#include <opencv2/core.hpp>

class Camera;

// Depth of the real scene, in METRES along the camera axis (same quantity as -viewSpace.z
// in the shaders), on the CPU and as an R32F texture. Stored top-down like the camera frame.
//
// Methods:
//   Learned           MiDaS v2.1 small (ONNX, via cv::dnn) on a worker thread. The network gives
//                     relative inverse depth; the anchor marker (whose metric depth is known from
//                     its pose) fixes the scale every frame. This is the only method that can
//                     produce real occlusion.
//   EdgeBased, VerticalGradient
//                     The original heuristics ("edges are near"), converted to metres with the old
//                     0.1 m + 1.5 m * d mapping so behaviour is unchanged, except that marker edges
//                     are now masked out (they made the cube occlude itself).
//   MarkerBased       Marker region at the marker's measured distance; edges 30% nearer.
class DepthEstimator {
public:

    enum class Method {
        EdgeBased,
        VerticalGradient,
        MarkerBased,
        Learned
    };

    struct Settings {
        Method method = Method::Learned;
        std::string modelPath;            // .onnx, required for Learned
        bool modelExpectsBGR = true;      // channel order the network was trained with
        int inputSize = 256;              // network input (square)
        int outputWidth = 320;            // depth map width for Learned (height keeps the aspect)
        float maxDepth = 10.0f;           // metres; "nothing here" value
    };

    DepthEstimator(int frameWidth, int frameHeight, const Settings& settings);

    ~DepthEstimator();

    DepthEstimator(const DepthEstimator&) = delete;

    DepthEstimator& operator=(const DepthEstimator&) = delete;

    // rgbFrame: camera.frame(). Uses the camera's marker corners, anchor pose and intrinsics.
    void estimateDepth(const cv::Mat& rgbFrame, const Camera& camera);

    const cv::Mat& getDepthMap() const { return depthMap_; }   // CV_32F, metres

    GLuint getDepthTexture() const { return depthTexture_; }

    void bindDepthTexture(int unit = 1) const;

    Method method() const { return settings_.method; }

    // Learned: true once the network has produced a scaled result
    bool hasMetricScale() const;

private:

    void estimateFromEdges(const cv::Mat& gray, const cv::Mat& markerMask);

    void estimateFromVerticalGradient(const cv::Mat& gray, const cv::Mat& markerMask);

    void estimateFromMarker(const cv::Mat& gray, const cv::Mat& markerMask, const Camera& camera);

    void uploadDepthToGPU();

    int frameWidth_;

    int frameHeight_;

    Settings settings_;

    cv::Mat depthMap_;   // CV_32F metres, top-down like the camera frame

    GLuint depthTexture_ = 0;

    struct LearnedWorker;                    // MiDaS + scale fit on a background thread
    std::unique_ptr<LearnedWorker> learned_;
};
