#include "Renderer.h"

Renderer::Renderer() {}

Renderer::Renderer(int width, int height)
: width_(width), height_(height) {}

Renderer::~Renderer() = default;

void Renderer::drawBackground(
    const Shader& shader,
    const Texture2D& texture) {
    glDisable(GL_DEPTH_TEST);

    // shader.use();
    texture.bind(0);
    shader.setInt("cameraTex", 0);

    quad_.draw();

    glEnable(GL_DEPTH_TEST);
}

// TODO: USE IT, NOT USED CURRENTLY
void Renderer::drawMesh(
    const Shader& shader,
    const Mesh& mesh,
    const glm::mat4& model,
    const glm::mat4& view,
    const glm::mat4& projection) {
    shader.use();
    shader.setMat4("model", model);
    shader.setMat4("view", view);
    shader.setMat4("projection", projection);

    // shader.setVec3("lightDir", glm::vec3(-0.3f, -1.0f, -0.2f));
    glm::vec3 lightDir = glm::normalize(glm::vec3(0.3f, 1.0f, 0.5f));
    shader.setVec3("lightDir", lightDir);
    shader.setVec3("baseColor", glm::vec3(0.2f, 0.8f, 0.3f));
    shader.setFloat("ambientStrength", 0.35f);

    mesh.draw();
}

void Renderer::drawVirtualObjects(
    const Shader& shader, 
    const std::vector<std::shared_ptr<VirtualObject>>& objects, 
    const glm::mat4& view, 
    const glm::mat4& projection) {
    for (auto& obj : objects) {
        obj->draw(shader, view, projection);
    }
}
