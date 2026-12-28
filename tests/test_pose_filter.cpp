#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <random>
#include <vector>

#include "vision/PoseFilter.h"

using Catch::Matchers::WithinAbs;

namespace {
constexpr double kPi = 3.14159265358979323846;
}   // namespace

// ---------------- Rotation helpers ----------------

TEST_CASE("Rodrigues vector survives the round trip through a quaternion") {
    const cv::Vec3d r(0.3, -1.2, 2.0);
    const cv::Vec3d back = rvecFromQuaternion(quaternionFromRvec(r));
    for (int i = 0; i < 3; ++i) CHECK_THAT(back[i], WithinAbs(r[i], 1e-12));
}

TEST_CASE("Rotation distance is the angle between two orientations") {
    CHECK_THAT(rotationDistance({0, 0, 0}, {0, 0, 1.0}), WithinAbs(1.0, 1e-12));
    // +3 rad and -3 rad about the same axis are 2*pi - 6 apart, not 6
    CHECK_THAT(rotationDistance({0, 0, 3.0}, {0, 0, -3.0}), WithinAbs(2.0 * kPi - 6.0, 1e-9));
}

// ---------------- IPPE ambiguity ----------------

TEST_CASE("Ambiguous IPPE solutions are resolved by the previous pose") {
    const std::vector<RigidPose> solutions = {{{0.5, 0, 0}, {0, 0, 1}}, {{-0.5, 0, 0}, {0, 0, 1}}};
    const RigidPose previous{{-0.45, 0, 0}, {0, 0, 1}};

    CHECK(pickPoseSolution(solutions, {0.20, 0.25}, previous) == 1);       // close errors: continuity wins
    CHECK(pickPoseSolution(solutions, {0.20, 1.50}, previous) == 0);       // clear winner: the image wins
    CHECK(pickPoseSolution(solutions, {0.20, 0.25}, std::nullopt) == 0);   // no history: best error
}

// ---------------- One-Euro filter ----------------

TEST_CASE("Pose filter removes jitter from a still marker") {
    PoseFilter filter;
    std::mt19937 rng(1);
    std::normal_distribution<double> noise(0.0, 0.001);   // 1 mm, 1 mrad

    double raw2 = 0.0, filtered2 = 0.0;
    for (int k = 0; k < 600; ++k) {   // 20 s at 30 fps
        const RigidPose m{{0.2 + noise(rng), 0.1 + noise(rng), 3.0 + noise(rng)},
                          {0.01 + noise(rng), 0.02 + noise(rng), 0.5 + noise(rng)}};
        const RigidPose f = filter.filter(m, k / 30.0);
        if (k < 60) continue;   // settle
        raw2 += std::pow(m.tvec[2] - 0.5, 2);
        filtered2 += std::pow(f.tvec[2] - 0.5, 2);
    }
    CHECK(filtered2 < raw2 / 4.0);   // RMS at least halved
}

TEST_CASE("Pose filter follows a moving marker with little lag") {
    PoseFilter filter;
    RigidPose f;
    for (int k = 0; k < 90; ++k) {   // 0.2 m/s for 3 s
        const double t = k / 30.0;
        f = filter.filter({{0, 0, 0.3 * t}, {0.2 * t, 0, 0.5}}, t);
    }
    CHECK(0.2 * 89 / 30.0 - f.tvec[0] < 0.01);   // under 1 cm behind
}

TEST_CASE("Pose filter does not average q and -q into a bogus rotation") {
    // Near 180 degrees the Rodrigues vector flips sign between frames; the rotation barely changes
    PoseFilter filter;
    filter.filter({{0, 0, 3.13}, {0, 0, 1}}, 0.0);
    const RigidPose f = filter.filter({{0, 0, -3.13}, {0, 0, 1}}, 1.0 / 30.0);
    CHECK(rotationDistance(f.rvec, {0, 0, 3.13}) < 0.02);
}
