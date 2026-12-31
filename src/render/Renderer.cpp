#include "Renderer.h"
#include "render/TextureUnits.h"

void Renderer::drawBackground(const Shader& shader, const Texture2D& texture) {
    glDisable(GL_DEPTH_TEST);

    shader.use();
    texture.bind(0);
    texture.bind(TextureUnit::kCamera);
    shader.setInt("cameraTex", TextureUnit::kCamera);
    quad_.draw();

    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawVirtualObjects(const Shader& shader,
                                  const std::vector<std::shared_ptr<VirtualObject>>& objects,
                                  const glm::mat4& view, const glm::mat4& projection) {
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);
    for (const auto& obj : objects) { obj->draw(shader); }
}
