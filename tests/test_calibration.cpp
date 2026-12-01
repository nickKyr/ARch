#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <string>

#include "vision/CameraCalibration.h"

using Catch::Matchers::WithinAbs;

// ---------------- Calibration ----------------

TEST_CASE("Calibration scales to a resolution with the same aspect") {
    CameraCalibration c;
    c.fx = 1400;
    c.fy = 1400;
    c.cx = 959.5f;
    c.cy = 539.5f;
    c.imageWidth = 1920;
    c.imageHeight = 1080;
    c.rms = 0.3;

    const auto s = c.scaledTo(1280, 720);
    REQUIRE(s.has_value());
    CHECK_THAT(s->fx, WithinAbs(1400.0 * 2 / 3, 1e-3));
    CHECK_THAT(s->cx, WithinAbs(639.5, 1e-3));       // still the exact centre
    CHECK_FALSE(c.scaledTo(640, 480).has_value());   // 4:3 crop: refuse
}

TEST_CASE("Calibration round-trips through YAML") {
    CameraCalibration c = CameraCalibration::placeholder(1280, 720);
    c.fx = 912.5f;
    c.dist.at<double>(0) = -0.12;
    c.rms = 0.41;
    const std::string path = "test_calibration.yaml";
    REQUIRE(c.save(path));
    const auto l = CameraCalibration::load(path);
    REQUIRE(l.has_value());
    CHECK_THAT(l->fx, WithinAbs(912.5, 1e-3));
    CHECK_THAT(l->dist.at<double>(0), WithinAbs(-0.12, 1e-9));
    CHECK(l->hasDistortion());
    CHECK_FALSE(l->isPlaceholder());
}
