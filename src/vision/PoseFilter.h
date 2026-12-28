#pragma once

#include <array>
#include <optional>
#include <vector>

#include <opencv2/core.hpp>

// Rigid pose in the OpenCV camera frame, as returned by cv::solvePnP:
// rvec = axis * angle (Rodrigues vector), tvec in metres.
struct RigidPose {
    cv::Vec3d rvec;
    cv::Vec3d tvec;
};

// Unit quaternion (w, x, y, z) <-> Rodrigues vector
std::array<double, 4> quaternionFromRvec(const cv::Vec3d& rvec);
cv::Vec3d rvecFromQuaternion(const std::array<double, 4>& q);

// Angle of the rotation that takes a's orientation to b's, radians in [0, pi]
double rotationDistance(const cv::Vec3d& rvecA, const cv::Vec3d& rvecB);

// A planar square seen in perspective has two pose solutions that fit its corners almost equally
// well (mirror tilts about the line of sight). solvePnPGeneric returns both, best first.
// When the second one's reprojection error is within `ambiguityRatio` of the best one, noise decides
// between them, so the one closer in rotation to the previous pose is taken instead.
// Returns the index into `solutions`.
int pickPoseSolution(const std::vector<RigidPose>& solutions, const std::vector<double>& reprojectionErrors,
                     const std::optional<RigidPose>& previous, double ambiguityRatio = 2.0);

// One-Euro filter (Casiez, Roussel, Vogel, CHI 2012) on a pose: a first-order low-pass whose cutoff
// frequency grows with the speed of the signal,  fc = minCutoff + beta * |speed|.
// Still marker: low cutoff, jitter removed. Moving marker: high cutoff, little lag.
// Translation is filtered in metres; rotation as a unit quaternion (kept in one hemisphere and
// renormalised), whose speed is about half the angular speed in rad/s.
class PoseFilter {
public:
    struct Settings {
        double minCutoff = 0.5;   // Hz, cutoff at rest: lower = smoother, more lag when starting to move
        double beta = 10.0;       // how fast the cutoff grows with speed: higher = less lag when moving
        double dCutoff = 1.0;     // Hz, cutoff of the speed estimate itself
    };

    PoseFilter() = default;
    explicit PoseFilter(const Settings& settings) : settings_(settings) {}

    // `time` in seconds, increasing. The first call (or the first after reset) returns its input.
    RigidPose filter(const RigidPose& measured, double time);

    void reset() { initialised_ = false; }
    bool initialised() const { return initialised_; }

private:
    template <int N>
    struct Channel {
        std::array<double, N> value{};
        std::array<double, N> speed{};
    };

    template <int N>
    std::array<double, N> step(Channel<N>& ch, const std::array<double, N>& x, double dt) const;

    Settings settings_;
    bool initialised_ = false;
    double lastTime_ = 0.0;
    Channel<3> translation_;
    Channel<4> rotation_;
};
