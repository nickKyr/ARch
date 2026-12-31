#include "DepthEstimator.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <thread>

#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>

#include "Camera.h"
#include "render/TextureUnits.h"

namespace {

// Old normalised depth d in [0,1] -> metres. Kept so the heuristics behave as before.
constexpr float kLegacyNear = 0.1f;
constexpr float kLegacyRange = 1.5f;
constexpr float kLegacyFar = 0.9f;

cv::Mat rectKernel(int size) { return cv::getStructuringElement(cv::MORPH_RECT, cv::Size(size, size)); }

void legacyToMetres(cv::Mat& d) { d.convertTo(d, CV_32F, kLegacyRange, kLegacyNear); }

// Filled, slightly grown polygons of all detected markers
cv::Mat markerMask(const cv::Size& size, const std::vector<std::vector<cv::Point2f>>& corners) {
    cv::Mat mask = cv::Mat::zeros(size, CV_8U);
    for (const auto& quad : corners) {
        std::vector<cv::Point> poly;
        poly.reserve(quad.size());
        for (const auto& p : quad) poly.emplace_back(cvRound(p.x), cvRound(p.y));
        cv::fillConvexPoly(mask, poly, cv::Scalar(255));
    }
    if (!corners.empty()) cv::dilate(mask, mask, rectKernel(9));
    return mask;
}

float sampleBilinear(const cv::Mat& m, float x, float y) {
    x = std::clamp(x, 0.0f, m.cols - 1.001f);
    y = std::clamp(y, 0.0f, m.rows - 1.001f);
    const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
    const float fx = x - x0, fy = y - y0;
    const float a = m.at<float>(y0, x0), b = m.at<float>(y0, x0 + 1);
    const float c = m.at<float>(y0 + 1, x0), d = m.at<float>(y0 + 1, x0 + 1);
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy;
}

double median(std::vector<double> v) {
    const auto mid = v.begin() + v.size() / 2;
    std::nth_element(v.begin(), mid, v.end());
    return *mid;
}

}   // namespace

// ---------------------------------------------------------------------------
// Learned depth: MiDaS v2.1 small on a worker thread, scaled with the marker
// ---------------------------------------------------------------------------
struct DepthEstimator::LearnedWorker {
    struct Job {
        cv::Mat input;                              // RGB, inputSize x inputSize
        std::optional<Camera::AnchorPose> anchor;   // only fresh poses
        CameraCalibration calib;                    // intrinsics of the frame
        float markerLength = 0.0f;
    };

    LearnedWorker(const DepthEstimator::Settings& s, int frameW, int frameH)
        : settings(s), frameW(frameW), frameH(frameH) {
        net = cv::dnn::readNet(s.modelPath);   // throws if the file is missing or unreadable
        if (net.empty()) throw std::runtime_error("Cannot load depth model " + s.modelPath);
        outW = s.outputWidth;
        outH = std::max(1, static_cast<int>(std::lround(double(outW) * frameH / frameW)));
        // One inference on a blank image: a model that loads but has the wrong input or output
        // shape fails here, where the caller can fall back, instead of on every frame
        infer(cv::Mat::zeros(s.inputSize, s.inputSize, CV_8UC3));
        thread = std::thread([this] { run(); });
    }

    ~LearnedWorker() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stop = true;
        }
        wake.notify_one();
        thread.join();
    }

    void submit(Job job) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            pending = std::move(job);   // latest frame wins; older pending jobs are dropped
        }
        wake.notify_one();
    }

    // Moves a new result into `out` if one is ready
    bool fetch(cv::Mat& out) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!resultReady) return false;
        cv::swap(out, result);
        resultReady = false;
        return true;
    }

    void run() {
        for (;;) {
            Job job;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock, [this] { return stop || pending.has_value(); });
                if (stop) return;
                if (!pending) continue;   // can't happen (see the predicate); makes the check visible
                job = std::move(*pending);
                pending.reset();
            }

            cv::Mat metric;
            try {
                metric = process(job);
            } catch (const std::exception& e) {   // an exception escaping a thread would terminate
                std::cerr << "[depth] inference failed: " << e.what() << "\n";
                continue;
            }
            if (metric.empty()) continue;

            std::lock_guard<std::mutex> lock(mutex);
            cv::swap(result, metric);
            resultReady = true;
        }
    }

    // Relative inverse depth from the network, resized to outW x outH
    cv::Mat infer(const cv::Mat& rgb) {
        // ImageNet normalisation per channel: (x/255 - mean) / std
        static const double mean[3] = {0.485, 0.456, 0.406};
        static const double stdv[3] = {0.229, 0.224, 0.225};
        std::vector<cv::Mat> ch;
        cv::split(rgb, ch);   // R, G, B
        for (int c = 0; c < 3; ++c) {
            ch[c].convertTo(ch[c], CV_32F, 1.0 / (255.0 * stdv[c]), -mean[c] / stdv[c]);
        }
        if (settings.modelExpectsBGR) std::swap(ch[0], ch[2]);
        cv::Mat normalized;
        cv::merge(ch, normalized);

        const cv::Mat blob = cv::dnn::blobFromImage(normalized);   // NCHW, no scaling, no swap
        net.setInput(blob);
        cv::Mat out = net.forward();   // 1x256x256 (or 1x1x256x256)

        const int n = settings.inputSize;
        CV_Assert(out.total() == static_cast<size_t>(n) * n);
        cv::Mat rel(n, n, CV_32F, out.ptr<float>());
        cv::Mat resized;
        cv::resize(rel, resized, cv::Size(outW, outH), 0, 0, cv::INTER_LINEAR);
        return resized;
    }

    // Fits  1/z = s * rel + b  on points of the marker, whose metric depth z is known
    bool fitScale(const cv::Mat& rel, const Job& job) {
        if (!job.anchor) return false;
        const auto& R = job.anchor->R;
        const auto& t = job.anchor->t;
        const auto& K = job.calib;
        const double h = 0.8 * job.markerLength / 2.0;   // stay off the marker border
        const float sx = float(outW) / frameW, sy = float(outH) / frameH;

        std::vector<double> r, iz;
        constexpr int kGrid = 9;
        for (int gy = 0; gy < kGrid; ++gy) {
            for (int gx = 0; gx < kGrid; ++gx) {
                const cv::Vec3d p(-h + 2 * h * gx / (kGrid - 1), -h + 2 * h * gy / (kGrid - 1), 0.0);
                const cv::Vec3d P = R * p + t;   // camera frame, metres
                if (P[2] <= 0.01) continue;
                const double u = K.fx * P[0] / P[2] + K.cx;   // frame pixels
                const double v = K.fy * P[1] / P[2] + K.cy;
                if (u < 0 || v < 0 || u >= frameW || v >= frameH) continue;
                const float rv = sampleBilinear(rel, float(u) * sx, float(v) * sy);
                if (rv <= 1e-6f) continue;
                r.push_back(rv);
                iz.push_back(1.0 / P[2]);
            }
        }
        if (r.size() < 20) return false;

        // Scale only (b = 0): robust, and the marker alone rarely spans enough depth for more
        std::vector<double> ratios(r.size());
        for (size_t i = 0; i < r.size(); ++i) ratios[i] = iz[i] / r[i];
        double s = median(ratios), b = 0.0;

        // Scale and shift when the marker is strongly tilted (wide range of depths)
        const auto [mn, mx] = std::minmax_element(iz.begin(), iz.end());
        if ((*mx - *mn) / *mx > 0.15) {
            double sr = 0, sz = 0, srr = 0, srz = 0;
            for (size_t i = 0; i < r.size(); ++i) {
                sr += r[i];
                sz += iz[i];
                srr += r[i] * r[i];
                srz += r[i] * iz[i];
            }
            const double nn = static_cast<double>(r.size());
            const double den = nn * srr - sr * sr;
            if (std::abs(den) > 1e-12) {
                const double s2 = (nn * srz - sr * sz) / den;
                const double b2 = (sz - s2 * sr) / nn;
                if (s2 > 0.0) {
                    s = s2;
                    b = b2;
                }
            }
        }

        // Temporal smoothing of the scale (the network's own scale drifts frame to frame)
        if (!hasScale) {
            scale = s;
            shift = b;
            hasScale = true;
        } else {
            scale += 0.3 * (s - scale);
            shift += 0.3 * (b - shift);
        }
        return true;
    }

    cv::Mat process(const Job& job) {
        const cv::Mat rel = infer(job.input);
        fitScale(rel, job);         // keeps the previous scale if the marker is not visible
        if (!hasScale) return {};   // no metric scale yet: no occlusion

        cv::Mat denom = rel * scale + shift;              // metric inverse depth
        cv::max(denom, 1.0 / settings.maxDepth, denom);   // far / invalid -> maxDepth
        cv::Mat metric;
        cv::divide(1.0, denom, metric);
        return metric;
    }

    DepthEstimator::Settings settings;
    int frameW, frameH, outW = 0, outH = 0;
    cv::dnn::Net net;

    // worker-only
    double scale = 0.0, shift = 0.0;
    std::atomic<bool> hasScale{false};   // read by the render thread

    std::thread thread;
    std::mutex mutex;
    std::condition_variable wake;
    std::optional<Job> pending;
    cv::Mat result;
    bool resultReady = false;
    bool stop = false;
};

// ---------------------------------------------------------------------------

DepthEstimator::DepthEstimator(int frameWidth, int frameHeight, const Settings& settings)
    : frameWidth_(frameWidth), frameHeight_(frameHeight), settings_(settings) {
    cv::Size size(frameWidth, frameHeight);
    if (settings_.method == Method::Learned) {
        learned_ = std::make_unique<LearnedWorker>(settings_, frameWidth, frameHeight);
        size = cv::Size(learned_->outW, learned_->outH);
    }
    // Until the first estimate arrives everything is "far": no occlusion
    depthMap_ = cv::Mat(size, CV_32F, cv::Scalar(settings_.maxDepth));

    glGenTextures(1, &depthTexture_);
    glActiveTexture(GL_TEXTURE0 + TextureUnit::kUpload);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, size.width, size.height, 0, GL_RED, GL_FLOAT,
                 depthMap_.ptr<float>());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

DepthEstimator::~DepthEstimator() {
    learned_.reset();   // joins the worker thread
    glDeleteTextures(1, &depthTexture_);
}

bool DepthEstimator::hasMetricScale() const {
    return settings_.method != Method::Learned || learned_->hasScale;
}

void DepthEstimator::estimateDepth(const cv::Mat& rgbFrame, const Camera& camera) {
    CV_Assert(rgbFrame.cols == frameWidth_ && rgbFrame.rows == frameHeight_);

    if (settings_.method == Method::Learned) {
        LearnedWorker::Job job;
        cv::resize(rgbFrame, job.input, cv::Size(settings_.inputSize, settings_.inputSize), 0, 0,
                   cv::INTER_AREA);
        if (const auto& anchor = camera.anchorPose(); anchor && anchor->fresh) job.anchor = anchor;
        job.calib = camera.calibration();
        job.markerLength = camera.markerLength();
        learned_->submit(std::move(job));

        if (learned_->fetch(depthMap_)) uploadDepthToGPU();
        return;
    }

    cv::Mat gray;
    cv::cvtColor(rgbFrame, gray, cv::COLOR_RGB2GRAY);
    const cv::Mat mask = markerMask(gray.size(), camera.markerCorners());

    switch (settings_.method) {
        case Method::EdgeBased: estimateFromEdges(gray, mask); break;
        case Method::VerticalGradient: estimateFromVerticalGradient(gray, mask); break;
        case Method::MarkerBased: estimateFromMarker(gray, mask, camera); break;
        case Method::Learned: break;
    }

    uploadDepthToGPU();
}

void DepthEstimator::bindDepthTexture(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
}

void DepthEstimator::estimateFromEdges(const cv::Mat& gray, const cv::Mat& mask) {
    cv::Mat edges, blurred;
    cv::Canny(gray, edges, 50, 150);
    edges.setTo(0, mask);   // the marker's own pattern is not an occluder
    cv::dilate(edges, edges, rectKernel(5));
    cv::GaussianBlur(edges, blurred, cv::Size(15, 15), 5.0);

    // Edge strength 0..255 maps to d = 1.0 (no edge, far) .. 0.3 (strong edge, near)
    blurred.convertTo(depthMap_, CV_32F, -0.7 / 255.0, 1.0);
    legacyToMetres(depthMap_);
}

void DepthEstimator::estimateFromVerticalGradient(const cv::Mat& gray, const cv::Mat& mask) {
    // Base layer: top row far (0.9), bottom row nearer (0.5)
    for (int y = 0; y < frameHeight_; ++y) {
        const float rowDepth = kLegacyFar - 0.4f * static_cast<float>(y) / frameHeight_;
        depthMap_.row(y).setTo(rowDepth);
    }

    // Pixels on edges are pulled towards the camera
    cv::Mat edges;
    cv::Canny(gray, edges, 30, 100);
    edges.setTo(0, mask);

    cv::Mat nearDepth = depthMap_ * 0.5f;
    cv::min(nearDepth, 0.3, nearDepth);
    nearDepth.copyTo(depthMap_, edges);

    cv::GaussianBlur(depthMap_, depthMap_, cv::Size(21, 21), 8.0);
    legacyToMetres(depthMap_);
}

void DepthEstimator::estimateFromMarker(const cv::Mat& gray, const cv::Mat& mask, const Camera& camera) {
    depthMap_.setTo(settings_.maxDepth);

    const auto& anchor = camera.anchorPose();
    if (!anchor) { return; }
    const float markerDepth = static_cast<float>(anchor->t[2]);   // measured, metres

    // Anything with edges outside the marker is assumed to be between the marker and the camera
    cv::Mat edges;
    cv::Canny(gray, edges, 40, 120);
    edges.setTo(0, mask);
    cv::dilate(edges, edges, rectKernel(7));
    depthMap_.setTo(markerDepth * 0.7f, edges);

    cv::GaussianBlur(depthMap_, depthMap_, cv::Size(25, 25), 10.0);
}

void DepthEstimator::uploadDepthToGPU() {
    // depthMap_ is top-down like the camera frame; the shader flips Y when sampling
    glActiveTexture(GL_TEXTURE0 + TextureUnit::kUpload);
    glBindTexture(GL_TEXTURE_2D, depthTexture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, depthMap_.cols, depthMap_.rows, GL_RED, GL_FLOAT,
                    depthMap_.ptr<float>());
}
