#pragma once
#include "FullscreenQuad.h"
#include "Shader.h"
#include "Texture2D.h"
#include "Mesh.h"
#include "VirtualObject.h"
#include <memory>
#include <vector>
#include <glm/glm.hpp>

/*
Draw order
Depth control
Central rendering logic
*/

class Renderer {
public:

    //- constructors
    
    Renderer(int width, int height);
    
    ~Renderer();

    void drawBackground(const Shader& shader,
                        const Texture2D& texture);

    void drawMesh(const Shader& shader,
                  const Mesh& mesh,
                  const glm::mat4& model,
                  const glm::mat4& view,
                  const glm::mat4& projection);

    void drawVirtualObjects(
        const Shader& shader, 
        const std::vector<std::shared_ptr<VirtualObject>>& objects, 
        const glm::mat4& view, 
        const glm::mat4& projection);

private:

    int width_;

    int height_;
    
    FullscreenQuad quad_;
};
