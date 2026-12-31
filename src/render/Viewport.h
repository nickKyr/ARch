#pragma once

#include <algorithm>
#include <cmath>

// A rectangle of the framebuffer, in pixels, origin bottom-left (as glViewport takes it)
struct Viewport {
    int x = 0, y = 0;
    int width = 0, height = 0;

    bool empty() const { return width <= 0 || height <= 0; }
};

// The largest rectangle with the image's aspect ratio that fits in the framebuffer, centred:
// bars left and right (pillarbox) or top and bottom (letterbox), never a stretched image.
// Empty when the framebuffer is (e.g. a minimised window).
inline Viewport fitAspect(int framebufferWidth, int framebufferHeight, int imageWidth, int imageHeight) {
    if (framebufferWidth <= 0 || framebufferHeight <= 0) return {};
    if (imageWidth <= 0 || imageHeight <= 0) return {0, 0, framebufferWidth, framebufferHeight};

    const double scale = std::min(static_cast<double>(framebufferWidth) / imageWidth,
                                  static_cast<double>(framebufferHeight) / imageHeight);
    const int w = std::clamp(static_cast<int>(std::lround(imageWidth * scale)), 1, framebufferWidth);
    const int h = std::clamp(static_cast<int>(std::lround(imageHeight * scale)), 1, framebufferHeight);
    return {(framebufferWidth - w) / 2, (framebufferHeight - h) / 2, w, h};
}
