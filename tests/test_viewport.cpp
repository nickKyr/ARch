#include <catch2/catch_test_macros.hpp>

#include "render/Viewport.h"

TEST_CASE("Same aspect fills the framebuffer") {
    const Viewport v = fitAspect(2560, 1440, 1280, 720);   // Retina window, 720p camera
    CHECK(v.x == 0);
    CHECK(v.y == 0);
    CHECK(v.width == 2560);
    CHECK(v.height == 1440);
}

TEST_CASE("A 4:3 camera in a 16:9 window gets bars left and right") {
    const Viewport v = fitAspect(1280, 720, 640, 480);
    CHECK(v.width == 960);   // 720 * 4 / 3
    CHECK(v.height == 720);
    CHECK(v.x == 160);   // (1280 - 960) / 2
    CHECK(v.y == 0);
}

TEST_CASE("A 16:9 camera in a tall window gets bars top and bottom") {
    const Viewport v = fitAspect(800, 1000, 1280, 720);
    CHECK(v.width == 800);
    CHECK(v.height == 450);   // 800 * 9 / 16
    CHECK(v.x == 0);
    CHECK(v.y == 275);   // (1000 - 450) / 2
}

TEST_CASE("A minimised window gives an empty viewport") {
    CHECK(fitAspect(0, 0, 1280, 720).empty());
    CHECK_FALSE(fitAspect(1280, 720, 1280, 720).empty());
}
