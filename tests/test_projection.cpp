#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <glm/glm.hpp>

#include "vision/CameraCalibration.h"

using Catch::Matchers::WithinAbs;

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 720;
constexpr float kNear = 0.01f;
constexpr float kFar = 100.0f;

// Deliberately off-centre principal point, so a sign error would show up
CameraCalibration testCalibration() {
    CameraCalibration c;
    c.fx = 1000.0f;
    c.fy = 990.0f;
    c.cx = 600.0f;
    c.cy = 380.0f;
    return c;
}

glm::vec3 toNdc(const glm::mat4& projection, const glm::vec3& glPoint) {
    const glm::vec4 clip = projection * glm::vec4(glPoint, 1.0f);
    return glm::vec3(clip) / clip.w;
}

} // namespace

TEST_CASE("Projection agrees with the OpenCV pinhole model") {
    const CameraCalibration calib = testCalibration();
    const glm::mat4 P = calib.projection(kWidth, kHeight, kNear, kFar);

    // A point in the OpenCV camera frame (X right, Y down, Z forward)
    const float X = 0.12f, Y = -0.07f, Z = 0.9f;
    const float u = calib.fx * X / Z + calib.cx;
    const float v = calib.fy * Y / Z + calib.cy;

    // The same point in the OpenGL camera frame, projected and mapped back to pixels
    const glm::vec3 ndc = toNdc(P, glm::vec3(X, -Y, -Z));
    const float uGl = (ndc.x * 0.5f + 0.5f) * kWidth;
    const float vGl = (1.0f - (ndc.y * 0.5f + 0.5f)) * kHeight;   // image origin is top-left

    CHECK_THAT(uGl, WithinAbs(u, 0.01));
    CHECK_THAT(vGl, WithinAbs(v, 0.01));
}

TEST_CASE("Near and far planes map to NDC depth -1 and +1") {
    const glm::mat4 P = testCalibration().projection(kWidth, kHeight, kNear, kFar);

    CHECK_THAT(toNdc(P, glm::vec3(0.0f, 0.0f, -kNear)).z, WithinAbs(-1.0, 1e-3));
    CHECK_THAT(toNdc(P, glm::vec3(0.0f, 0.0f, -kFar)).z, WithinAbs(1.0, 1e-3));
}

TEST_CASE("Centred principal point puts the optical axis at the screen centre") {
    CameraCalibration c = testCalibration();
    c.cx = kWidth / 2.0f;
    c.cy = kHeight / 2.0f;

    const glm::vec3 ndc = toNdc(c.projection(kWidth, kHeight, kNear, kFar),
                                glm::vec3(0.0f, 0.0f, -1.0f));
    CHECK_THAT(ndc.x, WithinAbs(0.0, 1e-6));
    CHECK_THAT(ndc.y, WithinAbs(0.0, 1e-6));
}