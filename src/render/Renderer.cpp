#include "Renderer.h"

Renderer::Renderer() {}

void Renderer::drawBackground(const Shader& shader,
                              const Texture2D& texture) {
    glDisable(GL_DEPTH_TEST);

    shader.use();
    texture.bind(0);
    shader.setInt("cameraTex", 0);

    quad_.draw();

    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawMesh(const Shader& shader,
                        const Mesh& mesh,
                        const glm::mat4& model,
                        const glm::mat4& view,
                        const glm::mat4& projection) {
    shader.use();
    shader.setMat4("model", model);
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);

    shader.setVec3("lightDir", glm::vec3(-0.3f, -1.0f, -0.2f));


    mesh.draw();
}
