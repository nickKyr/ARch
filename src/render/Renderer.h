#pragma once

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "FullscreenQuad.h"
#include "Shader.h"
#include "Texture2D.h"
#include "VirtualObject.h"

// Draw order and depth-state control for a frame:
// camera image first (no depth), then the virtual objects.
class Renderer {
public:

    void drawBackground(const Shader& shader, const Texture2D& texture);

    // The shader must already be in use, with its lighting/occlusion uniforms set
    void drawVirtualObjects(
        const Shader& shader,
        const std::vector<std::shared_ptr<VirtualObject>>& objects,
        const glm::mat4& view,
        const glm::mat4& projection);

private:

    FullscreenQuad quad_;
};