#include "PoseFilter.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double kPi = 3.14159265358979323846;

// Smoothing factor of a first-order low-pass with cutoff fc, sampled every dt seconds
double alpha(double cutoff, double dt) {
    const double tau = 1.0 / (2.0 * kPi * cutoff);
    return 1.0 / (1.0 + tau / dt);
}

double dot4(const std::array<double, 4>& a, const std::array<double, 4>& b) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
}

}   // namespace

std::array<double, 4> quaternionFromRvec(const cv::Vec3d& r) {
    const double angle = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    if (angle < 1e-12) return {1.0, 0.0, 0.0, 0.0};
    const double s = std::sin(angle / 2.0) / angle;
    return {std::cos(angle / 2.0), r[0] * s, r[1] * s, r[2] * s};
}

cv::Vec3d rvecFromQuaternion(const std::array<double, 4>& qIn) {
    // q and -q are the same rotation: use w >= 0 so the angle is in [0, pi]
    std::array<double, 4> q = qIn;
    if (q[0] < 0.0) {
        for (double& c : q) c = -c;
    }
    const double v = std::sqrt(q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (v < 1e-12) return {0.0, 0.0, 0.0};
    const double angle = 2.0 * std::atan2(v, q[0]);
    return {q[1] / v * angle, q[2] / v * angle, q[3] / v * angle};
}

double rotationDistance(const cv::Vec3d& a, const cv::Vec3d& b) {
    const double d = std::min(1.0, std::abs(dot4(quaternionFromRvec(a), quaternionFromRvec(b))));
    return 2.0 * std::acos(d);
}

int pickPoseSolution(const std::vector<RigidPose>& solutions, const std::vector<double>& errors,
                     const std::optional<RigidPose>& previous, double ambiguityRatio) {
    if (solutions.size() < 2 || errors.size() < 2 || !previous) return 0;
    // Clear winner: the image decides. (The small floor stops near-zero errors from looking ambiguous
    // only because both are tiny compared with nothing.)
    if (errors[1] > ambiguityRatio * std::max(errors[0], 1e-3)) return 0;
    // Ambiguous: the true pose moves continuously, the mirror solution jumps
    return rotationDistance(solutions[1].rvec, previous->rvec) <
                   rotationDistance(solutions[0].rvec, previous->rvec)
               ? 1
               : 0;
}

template <int N>
std::array<double, N> PoseFilter::step(Channel<N>& ch, const std::array<double, N>& x, double dt) const {
    // Speed, itself low-passed (a raw finite difference is mostly noise)
    const double aD = alpha(settings_.dCutoff, dt);
    double speed2 = 0.0;
    for (int i = 0; i < N; ++i) {
        const double raw = (x[i] - ch.value[i]) / dt;
        ch.speed[i] += aD * (raw - ch.speed[i]);
        speed2 += ch.speed[i] * ch.speed[i];
    }
    // Cutoff grows with speed; one cutoff for all components keeps the vector's direction intact
    const double a = alpha(settings_.minCutoff + settings_.beta * std::sqrt(speed2), dt);
    for (int i = 0; i < N; ++i) ch.value[i] += a * (x[i] - ch.value[i]);
    return ch.value;
}

RigidPose PoseFilter::filter(const RigidPose& measured, double time) {
    const std::array<double, 3> t{measured.tvec[0], measured.tvec[1], measured.tvec[2]};
    std::array<double, 4> q = quaternionFromRvec(measured.rvec);

    if (!initialised_) {
        translation_ = {t, {}};
        rotation_ = {q, {}};
        lastTime_ = time;
        initialised_ = true;
        return measured;
    }

    const double dt = time - lastTime_;
    if (dt <= 0.0)
        return {rvecFromQuaternion(rotation_.value),
                {translation_.value[0], translation_.value[1], translation_.value[2]}};
    lastTime_ = time;

    // q and -q are the same rotation; average only within one hemisphere
    if (dot4(q, rotation_.value) < 0.0) {
        for (double& c : q) c = -c;
    }

    const auto tf = step<3>(translation_, t, dt);
    auto qf = step<4>(rotation_, q, dt);
    const double n = std::sqrt(dot4(qf, qf));
    for (double& c : qf) c /= n;
    rotation_.value = qf;

    return {rvecFromQuaternion(qf), {tf[0], tf[1], tf[2]}};
}
