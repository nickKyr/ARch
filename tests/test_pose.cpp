#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "vision/Pose.h"

using Catch::Matchers::WithinAbs;

namespace {

constexpr double kTol = 1e-5;

glm::vec3 toCamera(const glm::mat4& view, const glm::vec3& worldPoint) {
    return glm::vec3(view * glm::vec4(worldPoint, 1.0f));
}

} // namespace

TEST_CASE("Marker one metre in front of the camera lands on the OpenGL -Z axis") {
    // OpenCV: camera looks along +Z. OpenGL: camera looks along -Z.
    const glm::mat4 view = viewFromMarkerPose({0.0, 0.0, 0.0}, {0.0, 0.0, 1.0});

    const glm::vec3 p = toCamera(view, glm::vec3(0.0f));
    CHECK_THAT(p.x, WithinAbs(0.0, kTol));
    CHECK_THAT(p.y, WithinAbs(0.0, kTol));
    CHECK_THAT(p.z, WithinAbs(-1.0, kTol));
}

TEST_CASE("OpenCV Y-down becomes OpenGL Y-up") {
    // A marker below the optical axis has positive Y in OpenCV, negative Y in OpenGL
    const glm::mat4 view = viewFromMarkerPose({0.0, 0.0, 0.0}, {0.0, 0.2, 1.0});

    const glm::vec3 p = toCamera(view, glm::vec3(0.0f));
    CHECK_THAT(p.y, WithinAbs(-0.2, kTol));
    CHECK_THAT(p.z, WithinAbs(-1.0, kTol));
}

TEST_CASE("World +Y is the marker normal") {
    // Marker facing the camera: rotated 180 degrees about X, one metre away.
    // A point 10 cm "above" the marker must be 10 cm closer to the camera.
    const glm::mat4 view =
        viewFromMarkerPose({glm::pi<double>(), 0.0, 0.0}, {0.0, 0.0, 1.0});

    const glm::vec3 p = toCamera(view, glm::vec3(0.0f, 0.1f, 0.0f));
    CHECK_THAT(p.x, WithinAbs(0.0, kTol));
    CHECK_THAT(p.y, WithinAbs(0.0, kTol));
    CHECK_THAT(p.z, WithinAbs(-0.9, kTol));
}

TEST_CASE("View matrix is a proper rigid transform") {
    // Determinant +1: a rotation, with no mirroring introduced by the axis flip
    const glm::mat4 view = viewFromMarkerPose({0.3, -0.5, 0.2}, {0.1, -0.05, 0.8});

    CHECK_THAT(glm::determinant(glm::mat3(view)), WithinAbs(1.0, 1e-4));
}