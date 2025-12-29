#pragma once
#include "FullscreenQuad.h"
#include "Shader.h"
#include "Texture2D.h"
#include "Mesh.h"

/*
Draw order
Depth control
Central rendering logic
*/

class Renderer {
public:
    Renderer();

    void drawBackground(const Shader& shader,
                        const Texture2D& texture);

    void drawMesh(const Shader& shader,
                  const Mesh& mesh,
                  const glm::mat4& model,
                  const glm::mat4& view,
                  const glm::mat4& projection);

private:
    FullscreenQuad quad_;
};
